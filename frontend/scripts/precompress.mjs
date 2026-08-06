import { readdirSync, readFileSync, writeFileSync } from 'node:fs';
import { extname, join } from 'node:path';
import { gzipSync } from 'node:zlib';

const COMPRESSIBLE = new Set(['.js', '.css', '.html', '.svg', '.json', '.map']);
const MIN_BYTES = 1024;

const root = process.argv[2] ?? 'dist';
let written = 0;
let bytesIn = 0;
let bytesOut = 0;

function walk(dir) {
  for (const entry of readdirSync(dir, { withFileTypes: true })) {
    const path = join(dir, entry.name);
    if (entry.isDirectory()) {
      walk(path);
      continue;
    }
    if (!COMPRESSIBLE.has(extname(entry.name))) {
      continue;
    }
    const source = readFileSync(path);
    if (source.length <= MIN_BYTES) {
      continue;
    }
    const compressed = gzipSync(source, { level: 9 });
    if (compressed.length >= source.length) {
      continue;
    }
    writeFileSync(`${path}.gz`, compressed);
    written += 1;
    bytesIn += source.length;
    bytesOut += compressed.length;
  }
}

walk(root);
const kib = (n) => (n / 1024).toFixed(1);
console.log(
  `precompress: ${written} files in ${root}/ gzipped, ${kib(bytesIn)} KiB -> ${kib(bytesOut)} KiB`,
);
