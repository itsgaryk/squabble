// Turns the player's Quarrel file into the game's own files and keeps them in the browser. The file is
// read here, on the player's device, and goes nowhere else.
//
// The sound takes nearly all the time, so the importer goes over it twice: first to collect the sounds, which
// a few sound workers then convert side by side, and then for real, with those results.
"use strict";
importScripts("storage.js", "import.js", "sound-pool.js");

// How much of the whole each step is.
const kSteps = { check: [0, 0.04], collect: [0.04, 0.08], sound: [0.08, 0.88], convert: [0.88, 0.97], keep: [0.97, 1] };
let step = kSteps.check;
let told = -1;

function progress(part) {
  const whole = step[0] + (step[1] - step[0]) * Math.min(1, part);
  if (whole - told < 0.002 && whole < 1) return;
  told = whole;
  postMessage({ progress: whole });
}

function* filesBelow(FS, folder, prefix = "") {
  for (const name of FS.readdir(folder)) {
    if (name === "." || name === "..") continue;
    const path = `${folder}/${name}`;
    if (FS.isDir(FS.stat(path).mode)) yield* filesBelow(FS, path, `${prefix}${name}/`);
    else yield [prefix + name, FS.readFile(path)];
  }
}

async function importGame(file) {
  const sounds = [];
  const importer = await ImportModule({ onProgress: progress, printErr: (text) => console.warn(text) });
  const { FS } = importer;
  const call = (name, argument) => {
    const problem = importer.ccall(name, "string", ["string"], [argument]);
    if (problem) throw new Error(problem);
  };

  FS.mkdir("/file");
  FS.mount(importer.WORKERFS, { blobs: [{ name: "game", data: file }] }, "/file");
  call("OpenGameFile", "/file/game");

  step = kSteps.collect;
  importer.convertSound = (input, output, samples, quality) => {
    // The importer first tries whether sound can be converted at all, once: not one of the game's.
    if (!input.endsWith("/probe.wav")) sounds.push({ input: FS.readFile(input), samples, quality });
    FS.writeFile(output, "-"); // the importer wants to see something
    return 0;
  };
  call("CollectSounds", "/collect");

  const lengths = sounds.map((s) => s.samples);
  step = kSteps.sound;
  const converted = await convertSounds(sounds, progress);

  step = kSteps.convert;
  let next = 0;
  importer.convertSound = (input, output, samples) => {
    if (samples !== lengths[next]) throw new Error("The sounds came in another order.");
    const bytes = converted[next];
    converted[next++] = null;
    if (!bytes) return 1;
    FS.writeFile(output, bytes);
    return 0;
  };
  call("InstallGame", "/assets");

  step = kSteps.keep;
  progress(0);
  await GameStore.save(importer.ccall("RetImporterId", "string"), filesBelow(FS, "/assets"));
  progress(1);
}

onmessage = async ({ data: file }) => {
  try {
    await importGame(file);
    postMessage({ done: true });
  } catch (error) {
    console.error(error);
    const full = error?.name === "QuotaExceededError";
    postMessage({ error: full ? "There is not enough room for the game in this browser. It needs about 120 MB."
                              : String(error?.message || error) });
  }
};
