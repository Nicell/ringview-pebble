function parseResponse(response) {
    if (!response) return null;
    const candidates = [String(response)];
    try {
        candidates.push(decodeURIComponent(String(response)));
    } catch (error) {
        // The response may already be decoded by Pebble.
    }
    for (let index = 0; index < candidates.length; index++) {
        try {
            const value = JSON.parse(candidates[index]);
            if (!value || value.action !== "disconnect")
                continue;
            return value;
        } catch (error) {
            // Try the next representation.
        }
    }
    for (let index = 0; index < candidates.length; index++) {
        const values = parseParams(candidates[index]);
        if (values.access_token || values.error) {
            values.action = values.access_token ? "oauth" : "oauth_error";
            return values;
        }
    }
    return null;
}

function decode(value) {
    try {
        return decodeURIComponent(String(value || "").replace(/\+/g, " "));
    } catch (error) {
        return "";
    }
}

function parseParams(value) {
    const result = {};
    String(value || "").replace(/^[?#]/, "").split("&")
        .forEach(function (part) {
            if (!part) return;
            const split = part.indexOf("=");
            const key = decode(split < 0 ? part : part.slice(0, split));
            const item = decode(split < 0 ? "" : part.slice(split + 1));
            if (key && result[key] === undefined) result[key] = item;
        });
    return result;
}

module.exports = { parseParams, parseResponse };
