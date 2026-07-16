const fs = require("fs");
const path = require("path");

const root = path.resolve(__dirname, "..");
const keys = require(path.join(root, "package.json")).pebble.messageKeys;

function writeIfChanged(relativePath, content) {
    const output = path.join(root, relativePath);
    if (!fs.existsSync(output) || fs.readFileSync(output, "utf8") !== content)
        fs.writeFileSync(output, content);
}

const cHeader = `#pragma once

// Generated from package.json pebble.messageKeys. Do not edit.
${Object.keys(keys).map(key => `#define PROTOCOL_${key} ${keys[key]}`).join("\n")}
`;

const jsModule = `// Generated from package.json pebble.messageKeys. Do not edit.
module.exports = ${JSON.stringify(keys, null, 4)};
`;

const settingsDirectory = path.join(root, "src", "settings");
const settingsAssets = {
    PAGE_HTML: fs.readFileSync(path.join(settingsDirectory, "page.html"), "utf8"),
    PAGE_CSS: fs.readFileSync(path.join(settingsDirectory, "page.css"), "utf8"),
    PAGE_JS: fs.readFileSync(path.join(settingsDirectory, "page.js"), "utf8"),
    ERROR_HTML: fs.readFileSync(path.join(settingsDirectory, "error.html"), "utf8")
};
const settingsModule = `// Generated from src/settings/. Do not edit.
module.exports = ${JSON.stringify(settingsAssets, null, 4)};
`;

writeIfChanged("src/c/protocol.generated.h", cHeader);
writeIfChanged("src/pkjs/protocol.generated.js", jsModule);
writeIfChanged("src/pkjs/config_page.generated.js", settingsModule);
