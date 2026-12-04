#!/usr/bin/env python3
"""
Downloads the chord recognition test set (audio + reference chords) into
benchmark/data/. Standard library only (Python 3.8+).

Sources (both CC BY 4.0, see benchmark/README.md):
  * AAM  - Artificial Audio Multitracks (Ostermann, Vatolkin, Ebeling 2023),
           zenodo.org/records/5794629: original multi-instrument pieces
           rendered from real instrument samples, with chord / beat / key
           annotations.
  * GuitarSet (Xi, Bittner, Pauwels, Ye, Bello 2018),
           zenodo.org/records/3371780: real acoustic guitar recordings
           (comping), with performed chord annotations.
  * Schubert Winterreise Dataset (Weiss et al. 2021, CC BY 3.0),
           zenodo.org/records/10839767: two voice + piano performances
           (HU33 public domain; SC06 CC BY-NC-ND 3.0), chord annotations
           with sevenths, ninths, diminished and augmented chords.

The audio archives are big (AAM mixes: 14.7 GB per 1000 tracks), so only the
requested tracks are extracted, through HTTP range requests on the remote zip.

    python benchmark/download_dataset.py              # 40 AAM + 20 GuitarSet tracks
    python benchmark/download_dataset.py --aam 100 --guitarset 0
    python benchmark/download_dataset.py --aam 0 --guitarset 0 --winterreise
"""
import argparse
import io
import json
import os
import re
import struct
import sys
import time
import urllib.request
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(HERE, "data")

AAM_RECORD = "https://zenodo.org/records/5794629/files/"
GUITARSET_RECORD = "https://zenodo.org/records/3371780/files/"
WINTERREISE_ZIP = "https://zenodo.org/records/10839767/files/Schubert_Winterreise_Dataset_v2-1.zip?download=1"
USER_AGENT = "mbox2-benchmark/1.0 (python urllib)"


# -- Remote zip: read only the members we need ------------------------------------

class RemoteFile:
    def __init__(self, url):
        self.url = url
        self._size = None

    def _open(self, headers):
        req = urllib.request.Request(self.url, headers={"User-Agent": USER_AGENT, **headers})
        return urllib.request.urlopen(req, timeout=120)

    def size(self):
        if self._size is None:
            with self._open({"Range": "bytes=0-0"}) as r:
                cr = r.headers.get("Content-Range")
                if r.status != 206 or not cr:
                    raise RuntimeError("the server does not support range requests: " + self.url)
                self._size = int(cr.split("/")[-1])
        return self._size

    def read(self, start, length):
        end = start + length - 1
        for attempt in range(5):
            try:
                with self._open({"Range": "bytes=%d-%d" % (start, end)}) as r:
                    if r.status != 206:
                        raise RuntimeError("expected a partial response")
                    data = r.read()
                if len(data) == length:
                    return data
            except Exception as e:  # network hiccup or rate limit: retry
                if attempt == 4:
                    raise
                wait = 60 * (attempt + 1) if getattr(e, "code", None) == 429 else 2
                print("  retry in %d s (%s)" % (wait, e), file=sys.stderr)
                time.sleep(wait)
        raise RuntimeError("short read")


class RemoteZip:
    def __init__(self, source):
        self.src = source
        self.entries = self._central_directory()

    def _central_directory(self):
        size = self.src.size()
        tail_len = min(size, 1 << 16)
        tail = self.src.read(size - tail_len, tail_len)
        eocd = tail.rfind(b"PK\x05\x06")
        if eocd < 0:
            raise RuntimeError("not a zip file")
        (_, _, _, _, count, cd_size, cd_offset, _) = struct.unpack("<4sHHHHIIH", tail[eocd:eocd + 22])
        loc = tail.rfind(b"PK\x06\x07", 0, eocd)
        if loc >= 0:  # zip64
            (_, _, z64_offset, _) = struct.unpack("<4sIQI", tail[loc:loc + 20])
            z64 = self.src.read(z64_offset, 56)
            (_, _, _, _, _, _, _, count, cd_size, cd_offset) = struct.unpack("<4sQHHIIQQQQ", z64)
        cd = self.src.read(cd_offset, cd_size)
        entries, p = {}, 0
        for _ in range(count):
            (sig, _, _, _, method, _, _, _, csize, usize, nlen, xlen, clen, _, _, _, offset) = \
                struct.unpack("<4sHHHHHHIIIHHHHHII", cd[p:p + 46])
            if sig != b"PK\x01\x02":
                raise RuntimeError("bad central directory")
            name = cd[p + 46:p + 46 + nlen].decode("utf-8", "replace")
            extra = cd[p + 46 + nlen:p + 46 + nlen + xlen]
            q = 0
            while q + 4 <= len(extra):  # zip64 extended information
                tag, ln = struct.unpack("<HH", extra[q:q + 4])
                if tag == 1:
                    vals, r = [], q + 4
                    for field in ("usize", "csize", "offset"):
                        cur = {"usize": usize, "csize": csize, "offset": offset}[field]
                        if cur == 0xFFFFFFFF:
                            vals.append((field, struct.unpack("<Q", extra[r:r + 8])[0]))
                            r += 8
                    for field, v in vals:
                        if field == "usize": usize = v
                        elif field == "csize": csize = v
                        else: offset = v
                q += 4 + ln
            entries[name] = (method, csize, usize, offset)
            p += 46 + nlen + xlen + clen
        return entries

    def names(self):
        return list(self.entries)

    def read(self, name):
        method, csize, usize, offset = self.entries[name]
        header = self.src.read(offset, 30)
        nlen, xlen = struct.unpack("<HH", header[26:30])
        data = self.src.read(offset + 30 + nlen + xlen, csize) if csize else b""
        if method == 0:
            return data
        if method == 8:
            return zlib.decompress(data, -15)
        raise RuntimeError("unsupported compression %d for %s" % (method, name))


def download_small(url, path):
    if os.path.exists(path):
        return path
    print("downloading", url)
    req = urllib.request.Request(url, headers={"User-Agent": USER_AGENT})
    with urllib.request.urlopen(req, timeout=300) as r, open(path + ".part", "wb") as f:
        while True:
            chunk = r.read(1 << 20)
            if not chunk:
                break
            f.write(chunk)
    os.replace(path + ".part", path)
    return path


def write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path + ".part", "wb") as f:
        f.write(data)
    os.replace(path + ".part", path)


# -- Chord labels ----------------------------------------------------------------------

def lab_line(start, end, label):
    return "%.3f\t%.3f\t%s\n" % (start, end, label)


# -- AAM ---------------------------------------------------------------------------------

def arff_rows(text):
    """Data rows of an ARFF file (AAM files have no @DATA line)."""
    import csv
    rows = []
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith(("@", "%")):
            continue
        rows.append(next(csv.reader([line], quotechar="'", skipinitialspace=True)))
    return rows


def aam_harte(label):
    """AAM chord names ('Fmaj', 'A#min', 'N.C.') -> Harte ('F:maj', 'A#:min', 'N')."""
    m = re.match(r"^([A-G][#b]?)(.*)$", label)
    if not m:
        return "N"
    quality = {"maj": "maj", "min": "min", "dim": "dim", "aug": "aug", "": "maj"}.get(m.group(2), m.group(2))
    return m.group(1) + ":" + quality


def aam_chord_lab(beatinfo, segments):
    """AAM beatinfo.arff (one row per quarter note) -> MIREX .lab, consecutive equal chords merged."""
    beats = [(float(r[0]), aam_harte(r[3])) for r in arff_rows(beatinfo) if len(r) >= 4]
    end_time = None
    for r in arff_rows(segments):
        if len(r) >= 2 and r[1] == "end":
            end_time = float(r[0])
    if not beats:
        return ""
    if end_time is None:
        end_time = beats[-1][0] + (beats[-1][0] - beats[-2][0] if len(beats) > 1 else 0.5)
    out = []
    for i, (t, label) in enumerate(beats):
        t_end = beats[i + 1][0] if i + 1 < len(beats) else end_time
        if out and out[-1][2] == label and abs(out[-1][1] - t) < 1e-6:
            out[-1][1] = t_end
        else:
            out.append([t, t_end, label])
    return "".join(lab_line(s, e, l) for s, e, l in out if e > s)


def flac_to_wav(flac_path):
    """Converts with ffmpeg when it is installed (mbox_chord_bench reads WAV only)."""
    import shutil
    import subprocess
    wav_path = os.path.splitext(flac_path)[0] + ".wav"
    if os.path.exists(wav_path) or shutil.which("ffmpeg") is None:
        return
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", flac_path, "-ac", "1", wav_path], check=True)


def fetch_aam(count, first):
    out_dir = os.path.join(DATA, "aam")
    raw_dir = os.path.join(out_dir, "raw")
    os.makedirs(raw_dir, exist_ok=True)
    ids = list(range(first, first + count))
    blocks = sorted({(i - 1) // 1000 for i in ids})
    for block in blocks:
        prefix = "%04d-%04d" % (block * 1000 + 1, block * 1000 + 1000)
        ann_zip = download_small(AAM_RECORD + prefix + "-annotations-v1.1.0.zip?download=1",
                                 os.path.join(raw_dir, prefix + "-annotations.zip"))
        import zipfile
        ann = zipfile.ZipFile(ann_zip)
        ann_names = ann.namelist()

        mixes = RemoteZip(RemoteFile(AAM_RECORD + prefix + "-audio-mixes.zip?download=1"))
        mix_names = mixes.names()
        for i in ids:
            if (i - 1) // 1000 != block:
                continue
            tag = "%04d" % i
            audio = [n for n in mix_names if re.search(r"(^|/)%s_mix\.(flac|wav)$" % tag, n)]
            beatinfo = [n for n in ann_names if n.endswith("%s_beatinfo.arff" % tag)]
            segments = [n for n in ann_names if n.endswith("%s_segments.arff" % tag)]
            if not audio or not beatinfo:
                print("AAM %s: audio or chords not found (audio=%s beatinfo=%s)" % (tag, audio[:1], beatinfo[:1]))
                continue
            ext = os.path.splitext(audio[0])[1].lower()
            audio_path = os.path.join(out_dir, "aam-" + tag + ext)
            if not os.path.exists(audio_path):
                print("AAM %s: %s" % (tag, audio[0]))
                write(audio_path, mixes.read(audio[0]))
            seg_text = ann.read(segments[0]).decode("utf-8", "replace") if segments else ""
            lab = aam_chord_lab(ann.read(beatinfo[0]).decode("utf-8", "replace"), seg_text)
            write(os.path.join(out_dir, "aam-" + tag + ".lab"), lab.encode())
            if ext == ".flac":
                flac_to_wav(audio_path)


# -- GuitarSet ---------------------------------------------------------------------------

def jams_chord_lab(jams_text):
    """Lead-sheet chords of a GuitarSet JAMS file -> .lab."""
    doc = json.loads(jams_text)
    chords = [a for a in doc["annotations"] if a["namespace"] == "chord"]
    if not chords:
        return ""
    # GuitarSet has two chord annotations: [0] the lead sheet the player was
    # given (C:min, F:7, A:hdim7...), [1] a semi-automatic transcription of what
    # was actually played, full of extensions and omissions ("D:(5,6,7,b2)/6").
    # The lead sheet is the harmonic structure we want to recover.
    ann = chords[0]
    lines = []
    for o in ann["data"]:
        lines.append(lab_line(o["time"], o["time"] + o["duration"], o["value"]))
    return "".join(lines)


def fetch_guitarset(count):
    import zipfile
    out_dir = os.path.join(DATA, "guitarset")
    raw_dir = os.path.join(out_dir, "raw")
    os.makedirs(raw_dir, exist_ok=True)
    ann_zip = zipfile.ZipFile(download_small(GUITARSET_RECORD + "annotation.zip?download=1",
                                             os.path.join(raw_dir, "annotation.zip")))
    # Comping only (the solos follow the melody, not the chords), spread over
    # the 6 players and the 5 styles.
    comps = sorted(n for n in ann_zip.namelist() if n.endswith("_comp.jams"))
    step = max(1, len(comps) // max(1, count))
    chosen = comps[::step][:count]
    audio = RemoteZip(RemoteFile(GUITARSET_RECORD + "audio_mono-mic.zip?download=1"))
    audio_names = audio.names()
    for n in chosen:
        base = os.path.basename(n)[:-len(".jams")]
        wav = [a for a in audio_names if os.path.basename(a).startswith(base) and a.endswith(".wav")]
        if not wav:
            print("GuitarSet %s: audio not found" % base)
            continue
        audio_path = os.path.join(out_dir, "gs-" + base + ".wav")
        if not os.path.exists(audio_path):
            print("GuitarSet %s" % base)
            write(audio_path, audio.read(wav[0]))
        write(os.path.join(out_dir, "gs-" + base + ".lab"), jams_chord_lab(ann_zip.read(n).decode()).encode())


# -- Schubert Winterreise ----------------------------------------------------------------

def winterreise_lab(csv_text):
    import csv
    out = []
    for row in csv.DictReader(io.StringIO(csv_text), delimiter=";"):
        label = row["shorthand"].strip()
        root, _, bass = label.partition("/")
        if ":" not in root:  # Harte: a bare root is a major triad
            root += ":maj"
        out.append(lab_line(float(row["start"]), float(row["end"]), root + ("/" + bass if bass else "")))
    return "".join(out)


def fetch_winterreise():
    # 24 songs x 2 performances with audio: HU33 (public domain) and SC06
    # (licence file: CC BY-NC-ND 3.0, never redistribute or modify it).
    out_dir = os.path.join(DATA, "winterreise")
    os.makedirs(out_dir, exist_ok=True)
    z = RemoteZip(RemoteFile(WINTERREISE_ZIP))
    names = z.names()
    for n in sorted(names):
        m = re.search(r"01_RawData/audio_wav/Schubert_D911-(\d\d)_(\w+)\.wav$", n)
        if not m:
            continue
        song, perf = m.groups()
        chords = [c for c in names if c.endswith("02_Annotations/ann_audio_chord/Schubert_D911-%s_%s.csv" % (song, perf))]
        if not chords:
            print("Winterreise %s %s: chords not found" % (song, perf))
            continue
        base = os.path.join(out_dir, "wr-%s_%s" % (song, perf))
        if not os.path.exists(base + ".wav"):
            print("Winterreise %s %s" % (song, perf))
            write(base + ".wav", z.read(n))
        write(base + ".lab", winterreise_lab(z.read(chords[0]).decode("utf-8")).encode())


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--aam", type=int, default=40, help="number of AAM tracks (default 40)")
    ap.add_argument("--aam-first", type=int, default=1, help="first AAM track number (1..3000)")
    ap.add_argument("--guitarset", type=int, default=20, help="number of GuitarSet comping tracks (default 20)")
    ap.add_argument("--winterreise", action="store_true",
                    help="Schubert Winterreise: 48 voice + piano recordings with sevenths (~360 MB)")
    args = ap.parse_args()
    if args.aam > 0:
        fetch_aam(args.aam, args.aam_first)
    if args.guitarset > 0:
        fetch_guitarset(args.guitarset)
    if args.winterreise:
        fetch_winterreise()
    print("done ->", DATA)


if __name__ == "__main__":
    main()
