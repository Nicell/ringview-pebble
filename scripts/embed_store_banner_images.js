#!/usr/bin/env node

const fs = require("node:fs");

const [sourcePath, outputPath, roundPath, timePath, roundFramePath,
  timeFramePath] = process.argv.slice(2);
if (!sourcePath || !outputPath || !roundPath || !timePath ||
    !roundFramePath || !timeFramePath) {
  throw new Error("Expected source, output, screenshots, and RePebble frame paths");
}

function pngDataUrl(path) {
  return `data:image/png;base64,${fs.readFileSync(path).toString("base64")}`;
}

const source = fs.readFileSync(sourcePath, "utf8");
const embedded = source
  .replace("../../screenshots/store/gabbro/01-readiness.png",
    pngDataUrl(roundPath))
  .replace("../../screenshots/store/emery/02-sleep-last-night.png",
    pngDataUrl(timePath))
  .replace("repebble-gabbro.png", pngDataUrl(roundFramePath))
  .replace("repebble-emery.png", pngDataUrl(timeFramePath));

if (embedded === source || embedded.includes("../../screenshots/") ||
    embedded.includes("repebble-")) {
  throw new Error("Banner screenshot placeholders were not fully replaced");
}

fs.writeFileSync(outputPath, embedded);
