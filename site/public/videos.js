// Plays the example videos, muted, while they are on screen. Visitors who ask for less motion start them by hand.
(() => {
  if (matchMedia('(prefers-reduced-motion: reduce)').matches || !('IntersectionObserver' in window)) return;
  const stopped = new WeakSet(); // paused by the visitor
  const ours = new WeakSet();
  const watch = new IntersectionObserver((entries) => entries.forEach(({ target, isIntersecting }) => {
    if (isIntersecting) { if (!stopped.has(target)) target.play().catch(() => {}); }
    else if (!target.paused) { ours.add(target); target.pause(); }
  }), { threshold: 0.4 });
  document.querySelectorAll('video').forEach((v) => {
    v.addEventListener('pause', () => { if (ours.has(v)) ours.delete(v); else stopped.add(v); });
    v.addEventListener('play', () => stopped.delete(v));
    watch.observe(v);
  });
})();
