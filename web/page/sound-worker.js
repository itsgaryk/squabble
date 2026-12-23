// Converts sounds one at a time; the import worker runs several of these at once.
"use strict";
importScripts("sound.js");

const ready = SoundModule();

onmessage = async ({ data: { job, input, samples, quality } }) => {
  const sound = await ready;
  sound.FS.writeFile("/in", input);
  const failed = sound.ccall("Convert", "number", ["string", "string", "number", "number"], ["/in", "/out", samples, quality]);
  const output = failed ? null : sound.FS.readFile("/out");
  postMessage({ job, output }, output ? [output.buffer] : []);
};
