// The page around the game: takes the player's Quarrel file, has it imported (import-worker.js) and starts the
// game with what was made of it.
"use strict";

const $ = (id) => document.getElementById(id);

function show(section) {
  for (const id of ["choose", "working", "ready"]) $(id).hidden = id !== section;
  $("remove").hidden = section !== "ready";
}

function problem(text) {
  $("problem").textContent = text;
  $("problem").hidden = !text;
}

async function look() {
  try {
    const importer = await GameStore.importer();
    $("again").hidden = importer === undefined;
    show(importer === kImporterId ? "ready" : "choose");
  } catch (error) {
    console.error(error);
    show("choose");
    problem("This browser does not let the page keep anything, which Squabble needs. A private window may be the reason.");
  }
}

// ---- importing ----

let importing = false;

async function importGame(file) {
  if (!file || importing) return;
  importing = true;
  problem("");
  show("working");
  $("doing").textContent = "Getting the game ready";
  $("bar").value = 0;
  // Screens that go dark stop the work on phones.
  const awake = await navigator.wakeLock?.request("screen").catch(() => null);
  const error = await new Promise((resolve) => {
    const worker = new Worker("import-worker.js");
    const end = (text) => {
      worker.terminate();
      resolve(text);
    };
    worker.onmessage = ({ data }) => {
      if (data.progress !== undefined) {
        $("bar").value = data.progress;
        $("doing").textContent = `Getting the game ready: ${Math.floor(data.progress * 100)}%`;
      } else {
        end(data.error || "");
      }
    };
    worker.onerror = (event) => end(`The game could not be imported. (${event.message || "The page did not load completely."})`);
    worker.postMessage(file);
  });
  importing = false;
  awake?.release();
  $("file").value = "";
  if (!error) navigator.storage?.persist?.().catch(() => {}); // not to be cleared to save room
  await look();
  if (error) problem(error);
}

$("file").onchange = () => importGame($("file").files[0]);
const start = $("start");
start.ondragover = (event) => {
  event.preventDefault();
  start.classList.add("over");
};
start.ondragleave = () => start.classList.remove("over");
start.ondrop = (event) => {
  event.preventDefault();
  start.classList.remove("over");
  if (!$("choose").hidden) importGame(event.dataTransfer.files[0]);
};
$("remove").onclick = async () => {
  if (!confirm("Remove the game's files from this browser? Your progress is kept.")) return;
  await GameStore.remove().catch((error) => problem(String(error)));
  look();
};

// ---- playing ----

function toggleFullScreen() {
  if (document.fullscreenElement) return document.exitFullscreen();
  return document.documentElement.requestFullscreen({ navigationUI: "hide" }).then(() => {
    // So that Escape goes back in the game (hold it to leave full screen), and phones turn. Not everywhere.
    navigator.keyboard?.lock?.(["Escape"]).catch(() => {});
    screen.orientation?.lock?.("landscape").catch(() => {});
  });
}

function loadScript(src) {
  return new Promise((resolve, reject) => {
    const script = document.createElement("script");
    script.src = src;
    script.onload = resolve;
    script.onerror = () => reject(new Error("The page did not load completely. Check your connection and try again."));
    document.head.append(script);
  });
}

async function play() {
  problem("");
  $("play").disabled = true;
  $("play").textContent = "Starting";
  try {
    await loadScript("game.js");
    const game = await GameModule({
      canvas: $("canvas"),
      preRun: [(module) => Object.assign(module.ENV, { SQUABBLE_PREF_PATH: "/save/", SQUABBLE_ASSETS: "/assets/" })],
      onQuit: () => game.FS.syncfs(false, () => location.reload()),
      onAbort: (what) => stopped(what),
    });
    const { FS } = game;
    FS.mkdir("/assets");
    const made = new Set();
    await GameStore.load((path, bytes) => {
      const folder = `/assets/${path}`.replace(/\/[^/]*$/, "");
      if (!made.has(folder)) FS.mkdirTree(folder);
      made.add(folder);
      FS.writeFile(`/assets/${path}`, bytes, { canOwn: true });
    });
    FS.mkdir("/save");
    FS.mount(game.IDBFS, { autoPersist: true }, "/save");
    await new Promise((resolve) => FS.syncfs(true, (error) => resolve(error && console.warn(error))));

    document.documentElement.classList.add("playing");
    $("start").hidden = true;
    $("canvas").hidden = false;
    $("touch").hidden = !matchMedia("(pointer: coarse)").matches;
    $("full").hidden = !document.fullscreenEnabled; // iPhones have none
    addEventListener("keydown", (event) => {
      if (event.key !== "F11" || event.repeat) return;
      event.preventDefault();
      event.stopImmediatePropagation();
      if (document.fullscreenEnabled) toggleFullScreen();
    }, true);
    const args = new URLSearchParams(location.search).getAll("arg"); // for tests: src/app/Main.cpp
    if (game.callMain(args)) throw new Error("The game could not start. Squabble needs a browser with WebGL 2.");
    document.body.append($("touch"), $("turn")); // SDL hides whatever else is on the page
    $("canvas").focus();
  } catch (error) {
    stopped(error?.message || error);
  }
}

function stopped(why) {
  console.error(why);
  document.documentElement.classList.remove("playing");
  $("canvas").hidden = $("touch").hidden = true;
  document.body.append($("start"));
  $("start").hidden = false;
  show("");
  problem(`Squabble has stopped. Reload the page to start again.\n(${why})`);
}

$("play").onclick = play;
for (const button of document.querySelectorAll("[data-key]")) {
  const { key } = button.dataset;
  const send = (type) => dispatchEvent(new KeyboardEvent(type, { key, code: key, bubbles: true, cancelable: true }));
  button.onclick = () => {
    send("keydown");
    setTimeout(send, 100, "keyup");
  };
}
$("full").onclick = () => toggleFullScreen().catch(() => {});

look();
