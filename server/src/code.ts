// Room codes: easy to read out, and without vowels, so that they never spell anything.
const kLetters = "BCDFGHJKLMNPQRSTVWXZ";
const kLength = 6; // 64 million

export function newCode(): string {
  let code = "";
  while (code.length < kLength) {
    // The bytes past the last whole round of letters would favour some of them.
    for (const byte of crypto.getRandomValues(new Uint8Array(kLength)))
      if (byte < 240 && code.length < kLength) code += kLetters.charAt(byte % kLetters.length);
  }
  return code;
}

export function validCode(code: string): boolean {
  return code.length === kLength && [...code].every((c) => kLetters.includes(c));
}
