// The imported game, kept in the browser's own database on this device: files packed into chunks,
// and an index of them. Used by the page and by the import worker.
"use strict";

const GameStore = (() => {
  const kChunk = 8 << 20;

  function open() {
    return new Promise((resolve, reject) => {
      const request = indexedDB.open("squabble-game", 1);
      request.onupgradeneeded = () => request.result.createObjectStore("game");
      request.onsuccess = () => resolve(request.result);
      request.onerror = () => reject(request.error);
    });
  }

  function done(transaction) {
    return new Promise((resolve, reject) => {
      transaction.oncomplete = () => resolve();
      transaction.onabort = () => reject(transaction.error || new Error("The browser did not keep the game."));
      transaction.onerror = () => {}; // an abort follows
    });
  }

  function get(db, key) {
    return new Promise((resolve, reject) => {
      const request = db.transaction("game").objectStore("game").get(key);
      request.onsuccess = () => resolve(request.result);
      request.onerror = () => reject(request.error);
    });
  }

  // files: [path, bytes] pairs, from a generator so that they need not all be in memory twice.
  // What was there stays until all of it is written.
  async function save(importer, files) {
    const db = await open();
    try {
      const transaction = db.transaction("game", "readwrite");
      const finished = done(transaction);
      const store = transaction.objectStore("game");
      store.clear();
      const index = { importer, chunks: 0, files: [] };
      let part = [], size = 0;
      const flush = () => {
        if (!size) return;
        const chunk = new Uint8Array(size);
        let at = 0;
        for (const [path, bytes] of part) {
          chunk.set(bytes, at);
          index.files.push([path, index.chunks, at, bytes.length]);
          at += bytes.length;
        }
        store.put(chunk.buffer, index.chunks++);
        part = [];
        size = 0;
      };
      for (const [path, bytes] of files) {
        if (size + bytes.length > kChunk) flush();
        part.push([path, bytes]);
        size += bytes.length;
      }
      flush();
      store.put(index, "index");
      await finished;
    } finally {
      db.close();
    }
  }

  // The importer that made what is kept, or undefined.
  async function importer() {
    const db = await open();
    try {
      return (await get(db, "index"))?.importer;
    } finally {
      db.close();
    }
  }

  // Calls onFile(path, bytes) for every file. The bytes are parts of the chunks, not copies.
  async function load(onFile) {
    const db = await open();
    try {
      const index = await get(db, "index");
      const chunks = await Promise.all(Array.from({ length: index.chunks }, (_, i) => get(db, i)));
      for (const [path, chunk, at, size] of index.files) onFile(path, new Uint8Array(chunks[chunk], at, size));
    } finally {
      db.close();
    }
  }

  async function remove() {
    const db = await open();
    try {
      const transaction = db.transaction("game", "readwrite");
      transaction.objectStore("game").clear();
      await done(transaction);
    } finally {
      db.close();
    }
  }

  return { save, importer, load, remove };
})();
