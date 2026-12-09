const fs = require("fs");
const path = require("path");

const ROOT = path.resolve(__dirname, "..");
const SRC = fs.existsSync(path.join(ROOT, "src", "premake5.lua")) ? path.join(ROOT, "src") : ROOT;
const VENDOR = path.join(SRC, "vendor");
const OUT = path.join(SRC, "Bin", "MTA", "licenses");
const EXTRA = path.join(ROOT, "tools", "license-texts");
const SOURCE_URL = (() => {
  try { return fs.readFileSync(path.join(ROOT, "tools", "source-url.txt"), "utf8").trim(); } catch { return ""; }
})();

const whole = p => () => fs.readFileSync(p, "utf8");
const vendor = (...p) => whole(path.join(VENDOR, ...p));
const extra = n => whole(path.join(EXTRA, n));
const header = (...p) => () => {
  const s = fs.readFileSync(path.join(VENDOR, ...p), "utf8");
  const blocks = [];
  const re = /\/\*[\s\S]*?\*\//g;
  let m;
  while ((m = re.exec(s.slice(0, 6000)))) if (/copyright|redistribut|permission|warranty|public domain|disclaims/i.test(m[0])) blocks.push(m[0]);
  if (!blocks.length) throw new Error("brak noty w " + p.join("/"));
  return blocks.join("\n\n");
};
const tail = (mark, ...p) => () => {
  const s = fs.readFileSync(path.join(VENDOR, ...p), "utf8");
  const i = s.lastIndexOf(mark);
  if (i < 0) throw new Error("brak noty w " + p.join("/"));
  return s.slice(i);
};

const LIBS = [
  ["AMD FidelityFX Super Resolution 1", "amd-fsr.txt", extra("amd-fsr.txt")],
  ["bcrypt", "bcrypt.txt", header("bcrypt", "crypt_blowfish.c")],
  ["CEF (Chromium Embedded Framework)", "cef.txt", vendor("cef3", "cef", "LICENSE.txt")],
  ["CEGUI 0.4.0 (wersja zmieniona przez MTA)", "cegui.txt", vendor("cegui-0.4.0-custom", "COPYING")],
  ["Crypto++", "cryptopp.txt", vendor("cryptopp", "License.txt")],
  ["curl", "curl.txt", vendor("curl", "COPYING")],
  ["Microsoft Detours", "detours.txt", vendor("detours", "4.0.1", "LICENSE.md")],
  ["discord-rpc", "discord-rpc.txt", vendor("discord-rpc", "discord", "LICENSE")],
  ["FreeType", "freetype.txt", vendor("freetype", "LICENSE.TXT")],
  ["Hanken Grotesk", "hanken-grotesk.txt", extra("hanken-grotesk.txt")],
  ["json-c", "json-c.txt", extra("json-c.txt")],
  ["ksignals", "ksignals.txt", vendor("ksignals", "LICENSE")],
  ["libjpeg 9f (Independent JPEG Group)", "libjpeg.txt", extra("libjpeg.txt")],
  ["libpng", "libpng.txt", vendor("libpng", "LICENSE")],
  ["Lua 5.1", "lua.txt", tail("/******", "lua", "src", "lua.h")],
  ["lunasvg", "lunasvg.txt", vendor("lunasvg", "LICENSE")],
  ["plutovg", "plutovg.txt", vendor("lunasvg", "plutovg", "LICENSE")],
  ["Mbed TLS", "mbedtls.txt", vendor("mbedtls", "LICENSE")],
  ["PCRE", "pcre.txt", header("pcre", "pcre.h")],
  ["PortAudio", "portaudio.txt", header("portaudio", "portaudio.h")],
  ["pthreads-win32", "pthreads.txt", vendor("pthreads", "include", "COPYING")],
  ["pthreads-win32 (LGPL)", "pthreads-lgpl.txt", vendor("pthreads", "include", "COPYING.LIB")],
  ["sparsehash", "sparsehash.txt", vendor("sparsehash", "COPYING")],
  ["Speex", "speex.txt", header("libspeex", "speex", "speex.h")],
  ["TinyXML", "tinyxml.txt", header("tinyxml", "tinyxml.h")],
  ["UnRAR", "unrar.txt", vendor("unrar", "license.txt")],
  ["zlib", "zlib.txt", header("zlib", "zlib.h")]
];

fs.rmSync(OUT, { recursive: true, force: true });
fs.mkdirSync(OUT, { recursive: true });
fs.copyFileSync(path.join(SRC, "LICENSE"), path.join(OUT, "GPL-3.0.txt"));
for (const [name, file, get] of LIBS) {
  const text = get();
  if (text.trim().length < 80) throw new Error("pusta licencja: " + name);
  fs.writeFileSync(path.join(OUT, file), text);
}
fs.copyFileSync(path.join(VENDOR, "cef3", "cef", "CREDITS.html"), path.join(OUT, "cef-credits.html"));

const list = LIBS.map(([n, f]) => `  ${n} - ${f}`).join("\r\n");
const source = SOURCE_URL || "adres nie jest jeszcze podany, zapytaj na Discordzie CM Launchera";
fs.writeFileSync(path.join(OUT, "CM-TURBO.txt"), `CM Turbo

CM Turbo jest zmienioną wersją Multi Theft Auto: San Andreas 1.6.
Podstawa: multitheftauto/mtasa-blue, gałąź release/1.6.0, commit a5cc07d71.

Prawa autorskie do MTA: (C) 2003-2026 Multi Theft Auto i współtwórcy.

CM Turbo jest wolnym oprogramowaniem na licencji GNU GPL w wersji 3. Możesz je kopiować, zmieniać
i rozpowszechniać na warunkach tej licencji. Jej treść jest w pliku GPL-3.0.txt.
CM Turbo jest rozpowszechniane BEZ ŻADNEJ GWARANCJI, także bez gwarancji przydatności do konkretnego celu.

Kod źródłowy tej wersji: ${source}

CM Turbo nie jest powiązane z zespołem Multi Theft Auto, Rockstar Games ani Take-Two Interactive.
Grand Theft Auto i powiązane znaki towarowe należą do ich właścicieli. Do gry potrzebna jest własna kopia GTA: San Andreas.

Biblioteki użyte w kliencie i ich licencje w tym folderze:
${list}
  Składniki Chromium - cef-credits.html

Ten program zawiera pracę Independent JPEG Group (This software is based in part on the work of the Independent JPEG Group).

Pliki dołączone bez zmian, na warunkach ich autorów:
  BASS i dodatki (bass*.dll, tags.dll) - Un4seen Developments i autorzy dodatków, https://www.un4seen.com
  netc.dll, netc_d.dll - zamknięty moduł sieciowy Multi Theft Auto dla zmienionych wersji gry
  D3DX9_42.dll, D3DCompiler_4*.dll - Microsoft Corporation
  vulkan-1.dll - Khronos Group, licencja Apache-2.0

Dodatki do gry: MTA\\addons\\ZRODLA.txt
`.replace(/\r?\n/g, "\r\n"));
console.log(`Licencje: ${LIBS.length + 3} plikow w ${OUT}`);
if (!SOURCE_URL) console.log("UWAGA: brak tools/source-url.txt, w nocie nie ma adresu kodu");
