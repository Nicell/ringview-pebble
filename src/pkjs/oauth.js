const CLIENT_ID = "306c1f4c-8b77-4415-9670-4ba6382ef42c";
const REDIRECT_URI = "pebblejs://close";
const REQUIRED_SCOPE = "daily heartrate";
const fallbackCrypto = require("./crypto_fallback");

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

function randomState(cryptoObject) {
    if (!cryptoObject || typeof cryptoObject.getRandomValues !== "function")
        throw new Error("Secure random values are unavailable");
    const bytes = new Uint8Array(24);
    cryptoObject.getRandomValues(bytes);
    let value = "";
    for (let index = 0; index < bytes.length; index++)
        value += (bytes[index] + 256).toString(16).slice(-2);
    return value;
}

function platformSeededState(accountToken, watchToken, counter, now, jitter) {
    if (!/^[0-9a-f]{32}$/i.test(String(accountToken || "")) ||
        !/^[0-9a-f]{32}$/i.test(String(watchToken || "")))
        throw new Error("Pebble platform tokens are unavailable");
    if (!Number.isFinite(counter) || counter < 1)
        throw new Error("OAuth state counter is invalid");
    const key = "RingView OAuth state v1\0" + accountToken + "\0" + watchToken;
    const message = String(now) + ":" + String(counter) + ":" + String(jitter);
    return fallbackCrypto.hmacSha256Hex(key, message).slice(0, 48);
}

function authorizeUrl(state) {
    return "https://cloud.ouraring.com/oauth/authorize" +
        "?response_type=token" +
        "&client_id=" + encodeURIComponent(CLIENT_ID) +
        "&redirect_uri=" + encodeURIComponent(REDIRECT_URI) +
        "&scope=" + encodeURIComponent(REQUIRED_SCOPE) +
        "&state=" + encodeURIComponent(state);
}

module.exports = {
    CLIENT_ID,
    REDIRECT_URI,
    REQUIRED_SCOPE,
    authorizeUrl,
    parseParams,
    platformSeededState,
    randomState
};
