// The playable chord circle: a chord drawn as a polygon on an octave of 12, 19 or 31 steps.
(() => {
  const root = document.getElementById('cercle');
  const find = (name) => root.querySelector('[data-' + name + ']');
  const FIFTH = { 12: 7, 19: 11, 31: 18 }; // steps in a fifth
  // Notes of each chord, counted in fifths from its root, so they exist in every tuning.
  const CHORDS = {
    maj: { fifths: [0, 4, 1], major: true },
    min: { fifths: [0, -3, 1] },
    dom: { fifths: [0, 4, 1, -2], major: true },
    dim: { fifths: [0, -3, -6] },
  };
  const FRENCH = document.documentElement.lang === 'fr';
  const NAMES = FRENCH
    ? { maj: 'Majeur', min: 'Mineur', dom: 'Septième', dim: 'Diminué' }
    : { maj: 'Major', min: 'Minor', dom: 'Seventh', dim: 'Diminished' };
  const state = { n: 31, chord: 'maj', root: 0 };
  let audio, output;
  let request = 0;
  let awakeUntil = -1; // when the last chord ends, in the time of the audio context

  const mod = (a, n) => ((a % n) + n) % n;
  const steps = () => CHORDS[state.chord].fifths.map((f) => mod(f * FIFTH[state.n], state.n));
  const place = (k, r) => {
    const a = (2 * Math.PI * k) / state.n - Math.PI / 2;
    return [50 + r * Math.cos(a), 50 + r * Math.sin(a)];
  };
  const put = (el, k, r) => {
    const [x, y] = place(k, r);
    el.style.left = x + '%';
    el.style.top = y + '%';
  };

  // The chord is computed ahead as one sound, so that the browser only has to play it: twenty
  // oscillators starting together crackled. Each note opens smoothly, over 15 ms.
  // lead: seconds of a hiss far too quiet to be heard, before the notes. Bluetooth headphones that
  // went to sleep crackle while they wake up, and pure silence does not always wake them.
  function render(rate, lead) {
    const attack = 0.015;
    const length = lead + 3.6;
    const buffer = audio.createBuffer(1, Math.ceil(length * rate), rate);
    const out = buffer.getChannelData(0);
    for (let k = 0; k < lead * rate; k++) out[k] = (Math.random() - 0.5) * 2e-4;
    steps().forEach((step, i) => {
      const freq = 261.63 * 2 ** ((state.root + step) / state.n);
      const first = Math.round((lead + i * 0.13) * rate);
      for (let h = 1; h <= 5; h++) {
        const turn = (2 * Math.PI * freq * h) / rate;
        const fade = Math.exp((-2.2 * Math.sqrt(h)) / rate);
        let level = 0.14 / (h * h);
        for (let k = 0; first + k < out.length; k++) {
          const t = k / rate;
          const open = t < attack ? 0.5 - 0.5 * Math.cos((Math.PI * t) / attack) : 1;
          out[first + k] += level * open * Math.sin(turn * k);
          level *= fade;
        }
      }
    });
    const tail = Math.round(0.3 * rate);
    for (let k = 0; k < tail; k++) out[out.length - 1 - k] *= k / tail;
    return buffer;
  }

  async function play() {
    const Context = window.AudioContext || window.webkitAudioContext;
    if (!Context) return;
    audio = audio || new Context({ latencyHint: 'playback' });
    const mine = (request += 1);
    const lead = audio.currentTime > awakeUntil ? 0.5 : 0;
    const sound = render(audio.sampleRate, lead);
    await audio.resume(); // the first time, the sound card takes a moment to open
    if (mine !== request) return; // another chord was asked for meanwhile
    const now = audio.currentTime;
    if (output) {
      output.gain.setValueAtTime(1, now);
      output.gain.linearRampToValueAtTime(0, now + 0.06);
    }
    const source = audio.createBufferSource();
    source.buffer = sound;
    output = audio.createGain();
    source.connect(output).connect(audio.destination);
    source.start(now + 0.05);
    awakeUntil = now + sound.duration;
  }

  function change(patch) {
    const rebuild = patch.n !== undefined && patch.n !== state.n;
    Object.assign(state, patch);
    if (rebuild) buildDots();
    draw();
    play();
  }

  function buildDots() {
    const box = find('dots');
    const names = {};
    [...'FCGDAEB'].forEach((name, i) => { names[mod((i - 1) * FIFTH[state.n], state.n)] = name; });
    box.replaceChildren();
    for (let k = 0; k < state.n; k++) {
      const dot = document.createElement('button');
      dot.type = 'button';
      dot.className = 'dot';
      dot.setAttribute('aria-label', (FRENCH ? 'Fondamentale : ' : 'Root: ')
        + (names[k] || 'note ' + (k + 1) + (FRENCH ? ' sur ' : ' of ') + state.n));
      dot.addEventListener('click', () => change({ root: k }));
      put(dot, k, 40);
      box.append(dot);
      if (names[k]) {
        const label = document.createElement('span');
        label.className = 'note';
        label.setAttribute('aria-hidden', 'true');
        label.textContent = names[k];
        put(label, k, 47);
        box.append(label);
      }
    }
  }

  function draw() {
    const notes = steps().map((s) => (s + state.root) % state.n);
    root.querySelectorAll('.dot').forEach((dot, k) => {
      const voice = notes.indexOf(k);
      if (voice < 0) delete dot.dataset.voice; else dot.dataset.voice = voice;
    });
    root.querySelector('polygon').setAttribute('points',
      [...notes].sort((a, b) => a - b).map((k) => place(k, 40).map((v) => v.toFixed(2)).join(',')).join(' '));
    root.querySelectorAll('[data-value]').forEach((b) =>
      b.setAttribute('aria-pressed', String(b.dataset.value === String(state.n) || b.dataset.value === state.chord)));

    const major = Boolean(CHORDS[state.chord].major);
    const cents = (steps()[1] * 1200) / state.n;
    const gap = cents - 1200 * Math.log2(major ? 5 / 4 : 6 / 5);
    const size = Math.abs(gap).toFixed(1);
    find('info').textContent = FRENCH
      ? 'En ' + state.n + ' notes par octave, la tierce ' + (major ? 'majeure' : 'mineure')
        + ' mesure ' + Math.round(cents) + ' cents : ' + size.replace('.', ',') + (Math.abs(gap) < 2 ? ' cent' : ' cents')
        + (gap > 0 ? ' de plus' : ' de moins') + ' que la tierce pure.'
      : 'With ' + state.n + ' notes per octave, the ' + (major ? 'major' : 'minor') + ' third is '
        + Math.round(cents) + ' cents wide, ' + size + (size === '1.0' ? ' cent' : ' cents')
        + (gap > 0 ? ' wider' : ' narrower') + ' than the pure third.';
  }

  function option(box, value, label, patch) {
    const b = document.createElement('button');
    b.type = 'button';
    b.dataset.value = value;
    b.textContent = label;
    b.addEventListener('click', () => change(patch));
    box.append(b);
  }

  for (const n of [12, 19, 31]) option(find('tets'), n, n, { n, root: 0 });
  for (const id of Object.keys(CHORDS)) option(find('quals'), id, NAMES[id], { chord: id });
  find('listen').addEventListener('click', play);
  buildDots();
  draw();
})();
