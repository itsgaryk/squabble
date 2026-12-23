"use strict";

// Converts every sound, the longest first, and gives the results in the order of `sounds`. A sound that
// can't be converted gives null.
function convertSounds(sounds, progress) {
  const total = sounds.reduce((sum, s) => sum + s.input.length, 0);
  const order = sounds.map((_, i) => i).sort((a, b) => sounds[b].input.length - sounds[a].input.length);
  const results = new Array(sounds.length).fill(null);
  const count = Math.min(8, Math.max(1, navigator.hardwareConcurrency || 2), sounds.length);
  let next = 0, finished = 0, converted = 0;

  return new Promise((resolve, reject) => {
    if (!sounds.length) return resolve(results);
    const workers = Array.from({ length: count }, () => new Worker("sound-worker.js"));
    const stop = () => workers.forEach((w) => w.terminate());
    const give = (worker) => {
      if (next === order.length) return;
      const job = order[next++];
      const { input, samples, quality } = sounds[job];
      sounds[job] = null;
      worker.size = input.length;
      worker.postMessage({ job, input, samples, quality }, [input.buffer]);
    };
    for (const worker of workers) {
      worker.onmessage = ({ data: { job, output } }) => {
        results[job] = output;
        converted += worker.size;
        progress(converted / total);
        if (++finished === order.length) {
          stop();
          resolve(results);
        } else {
          give(worker);
        }
      };
      worker.onerror = (event) => {
        stop();
        reject(new Error(`The sound could not be converted. (${event.message})`));
      };
      give(worker);
    }
  });
}
