const test = require("node:test");
const assert = require("node:assert/strict");

const authStorage = require("../src/pkjs/auth_storage");
const configBridge = require("../src/pkjs/config_bridge");
const configPage = require("../src/pkjs/config_page");
const fallbackCrypto = require("../src/pkjs/crypto_fallback");
const oauth = require("../src/pkjs/oauth");

function memoryStorage() {
    const values = new Map();
    return {
        getItem: key => values.has(key) ? values.get(key) : null,
        setItem: (key, value) => values.set(key, String(value)),
        removeItem: key => values.delete(key)
    };
}

test("builds direct custom-scheme authorization without a client secret", () => {
    const url = oauth.authorizeUrl("a".repeat(48));
    assert.match(url, /response_type=token/);
    assert.match(url, /client_id=306c1f4c-8b77-4415-9670-4ba6382ef42c/);
    assert.match(url, /redirect_uri=pebblejs%3A%2F%2Fclose/);
    assert.match(url, /scope=daily%20heartrate/);
    assert.doesNotMatch(url, /secret/i);
});

test("generates direct OAuth state only from secure randomness", () => {
    const state = oauth.randomState({
        getRandomValues: bytes => {
            for (let index = 0; index < bytes.length; index++)
                bytes[index] = 255 - index;
        }
    });
    assert.equal(state.length, 48);
    assert.equal(state.slice(0, 8), "fffefdfc");
    assert.throws(() => oauth.randomState(null));
});

test("uses verified HMAC-SHA-256 for the PKJS WebView fallback", () => {
    assert.equal(
        fallbackCrypto.hmacSha256Hex("key", "The quick brown fox jumps over the lazy dog"),
        "f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8");
});

test("derives distinct OAuth states from opaque Pebble tokens and a counter", () => {
    const account = "0123456789abcdef0123456789abcdef";
    const watch = "fedcba9876543210fedcba9876543210";
    const first = oauth.platformSeededState(account, watch, 1, 1234, 0.5);
    const second = oauth.platformSeededState(account, watch, 2, 1234, 0.5);
    assert.match(first, /^[0-9a-f]{48}$/);
    assert.notEqual(first, second);
    assert.throws(() => oauth.platformSeededState("bad", watch, 1, 1234, 0.5));
});

test("embedded settings page contains actions but no credential", () => {
    const url = configPage.page({ status: "ready", accessToken: "do-not-embed" },
                                "b".repeat(48));
    assert.match(url, /^data:text\/html;charset=utf-8,/);
    const html = decodeURIComponent(url.slice(url.indexOf(",") + 1));
    assert.match(html, /--accent:\s*#fa4a36/);
    assert.match(html, /Disconnect and delete/);
    assert.match(html, /Opening authorization/);
    assert.match(html, /redirect_uri=pebblejs%3A%2F%2Fclose/);
    assert.match(html, /pebblejs:\/\/close#/);
    assert.doesNotMatch(html, /%%[A-Z_]+%%/);
    assert.doesNotMatch(html, /do-not-embed/);
});

test("parses direct Oura fragments and the disconnect action", () => {
    const oauthResponse = configBridge.parseResponse(
        "access_token=a%2Bb&token_type=bearer&scope=daily%20heartrate" +
        "&expires_in=2592000&state=" + "c".repeat(48));
    assert.equal(oauthResponse.action, "oauth");
    assert.equal(oauthResponse.access_token, "a+b");
    assert.equal(oauthResponse.scope, "daily heartrate");

    const disconnect = configBridge.parseResponse(encodeURIComponent(
        JSON.stringify({ action: "disconnect" })));
    assert.deepEqual(disconnect, { action: "disconnect" });
    assert.equal(configBridge.parseResponse(JSON.stringify({
        action: "connect", access_token: "unvalidated"
    })), null);
});

test("authorization state is single-use, exact, and time-limited", () => {
    let clock = 1000;
    const storage = authStorage.create(memoryStorage(), () => clock);
    const state = "d".repeat(48);
    assert(storage.beginAuthorization(state));
    assert(!storage.consumeAuthorizationState("e".repeat(48)));
    assert(!storage.consumeAuthorizationState(state));

    assert(storage.beginAuthorization(state));
    clock += 15 * 60 * 1000 + 1;
    assert(!storage.consumeAuthorizationState(state));

    clock += 1;
    assert(storage.beginAuthorization(state));
    assert(storage.consumeAuthorizationState(state));
    assert(!storage.consumeAuthorizationState(state));
});
