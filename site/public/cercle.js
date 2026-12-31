// The playable chord circle: a chord drawn as a polygon on an octave of 12, 19 or 31 steps.
(() => {
  const root = document.getElementById('cercle');
  const find = (name) => root.querySelector('[data-' + name + ']');
  const FIFTH = { 12: 7, 19: 11, 31: 18 }; // steps in a fifth
  // Notes of each chord, counted in fifths from its root, so they exist in every tuning.
  const CHORDS = {
    maj: { label: 'Majeur', fifths: [0, 4, 1], major: true },
    min: { label: 'Mineur', fifths: [0, -3, 1] },
    dom: { label: 'Septième', fifths: [0, 4, 1, -2], major: true },
    dim: { label: 'Diminué', fifths: [0, -3, -6] },
  };
  const state = { n: 31, chord: 'maj', root: 0 };
  let audio, output;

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

  function play() {
    const Context = window.AudioContext || window.webkitAudioContext;
    if (!Context) return;
    audio = audio || new Context();
    audio.resume();
    if (output) output.gain.setTargetAtTime(0, audio.currentTime, 0.03);
    output = audio.createGain();
    output.gain.value = 0.16;
    output.connect(audio.destination);
    steps().forEach((step, i) => {
      const freq = 261.63 * 2 ** ((state.root + step) / state.n);
      const t = audio.currentTime + 0.03 + i * 0.13;
      for (let h = 1; h <= 5; h++) {
        const osc = audio.createOscillator();
        const gain = audio.createGain();
        osc.frequency.value = freq * h;
        gain.gain.setValueAtTime(0, t);
        gain.gain.linearRampToValueAtTime(0.9 / (h * h), t + 0.008);
        gain.gain.exponentialRampToValueAtTime(0.0008, t + 3.2 / Math.sqrt(h));
        osc.connect(gain).connect(output);
        osc.start(t);
        osc.stop(t + 3.3);
      }
    });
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
      dot.setAttribute('aria-label', 'Fondamentale : ' + (names[k] || 'note ' + (k + 1) + ' sur ' + state.n));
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
    const size = Math.abs(gap).toFixed(1).replace('.', ',');
    find('info').textContent = 'En ' + state.n + ' notes par octave, la tierce ' + (major ? 'majeure' : 'mineure')
      + ' mesure ' + Math.round(cents) + ' cents : ' + size + (Math.abs(gap) < 2 ? ' cent' : ' cents')
      + (gap > 0 ? ' de plus' : ' de moins') + ' que la tierce pure.';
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
  for (const [id, chord] of Object.entries(CHORDS)) option(find('quals'), id, chord.label, { chord: id });
  find('listen').addEventListener('click', play);
  buildDots();
  draw();
})();
