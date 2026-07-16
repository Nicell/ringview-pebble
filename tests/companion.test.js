const test = require("node:test");
const assert = require("node:assert/strict");

const authStorage = require("../src/pkjs/auth_storage");
const companionModule = require("../src/pkjs/companion");
const KEYS = require("../src/pkjs/protocol.generated");
const { healthFixture } = require("./health_fixture");

function memoryStorage() {
    const values = new Map();
    return {
        getItem: key => values.has(key) ? values.get(key) : null,
        setItem: (key, value) => values.set(key, String(value)),
        removeItem: key => values.delete(key)
    };
}

function setup() {
    const storage = authStorage.create(memoryStorage(), () => 1000);
    storage.saveAuth({
        access_token: "token", scope: "daily heartrate", expires_in: 3600
    });
    const calls = [];
    const sent = [];
    const revoked = [];
    const api = {
        fetchRecent: (token, callback) => calls.push({ token, callback }),
        revoke: (token, callback) => { revoked.push(token); callback(false); }
    };
    const companion = companionModule.create({
        api,
        storage,
        transport: { send: value => sent.push(value) }
    });
    return { calls, companion, revoked, sent, storage };
}

test("drops a delayed result after a newer watch request", () => {
    const value = setup();
    value.companion.handleRequest(1);
    value.companion.handleRequest(2);
    assert.equal(value.calls.length, 2);
    value.calls[0].callback(null, healthFixture({
        sleepScore: 1, readinessScore: 2, activityScore: 3,
        updatedAt: 10, dataDay: 20260712
    }));
    assert.equal(value.sent.length, 0);
    value.calls[1].callback(null, healthFixture({
        sleepScore: 80, readinessScore: 81, activityScore: 82,
        updatedAt: 20, dataDay: 20260713
    }));
    assert.equal(value.sent.length, 1);
    assert.equal(value.sent[0][KEYS.REQUEST_ID], 2);
    assert.equal(value.sent[0][KEYS.SLEEP_SCORE], 80);
    assert.equal(value.sent[0][KEYS.READINESS_DAY], 20260713);
    assert.equal(value.sent[0][KEYS.SLEEP_DETAIL_DAY], 20260713);
    assert.equal(value.sent[0][KEYS.STATE], companionModule.STATE.READY);
});

test("retains cached display values on an API failure", () => {
    const value = setup();
    value.storage.saveCache(healthFixture({
        sleepScore: 70, readinessScore: 71, activityScore: 72,
        updatedAt: 10, dataDay: 20260712
    }));
    value.companion.handleRequest(5);
    value.calls[0].callback({ kind: "api" });
    assert.equal(value.sent[0][KEYS.STATE], companionModule.STATE.API_ERROR);
    assert.equal(value.sent[0][KEYS.HAS_DATA], 1);
    assert.equal(value.sent[0][KEYS.ACTIVITY_SCORE], 72);
});

test("disconnect clears storage, requests revocation, and wakes watch", () => {
    const value = setup();
    const response = encodeURIComponent(JSON.stringify({ action: "disconnect" }));
    assert(value.companion.configurationClosed(response));
    assert.deepEqual(value.revoked, ["token"]);
    assert.equal(value.storage.getAuth().status, "missing");
    assert.equal(value.sent[0][KEYS.READY], 2);
});

test("disconnect invalidates an in-flight result so deleted data stays deleted", () => {
    const value = setup();
    value.companion.handleRequest(9);
    value.companion.configurationClosed(JSON.stringify({ action: "disconnect" }));
    value.calls[0].callback(null, healthFixture({
        sleepScore: 99, readinessScore: 98, activityScore: 97,
        updatedAt: 100, dataDay: 20260713
    }));
    assert.equal(value.storage.getCache(), null);
    assert.equal(value.sent.length, 1);
    assert.equal(value.sent[0][KEYS.READY], 2);
});

test("direct Oura callback validates state and stores token only on phone", () => {
    const value = setup();
    const state = "a".repeat(48);
    assert(value.storage.beginAuthorization(state));
    const response = "access_token=direct-token&token_type=bearer" +
        "&scope=daily%20heartrate&expires_in=2592000&state=" + state;
    assert(value.companion.configurationClosed(response));
    assert.equal(value.storage.getAuth().accessToken, "direct-token");
    assert.equal(value.sent[0][KEYS.READY], 2);
    assert.equal(JSON.stringify(value.sent).includes("direct-token"), false);
});

test("direct Oura callback rejects mismatched or replayed state", () => {
    const value = setup();
    const state = "b".repeat(48);
    assert(value.storage.beginAuthorization(state));
    const response = "access_token=attacker-token&token_type=bearer" +
        "&scope=daily%20heartrate&expires_in=2592000&state=" +
        "c".repeat(48);
    assert.equal(value.companion.configurationClosed(response), false);
    assert.equal(value.storage.getAuth().accessToken, "token");
    assert.equal(value.sent.length, 0);
    assert.equal(value.companion.configurationClosed(response), false);
});

test("direct Oura callback consumes a validated denial without changing auth", () => {
    const value = setup();
    const state = "d".repeat(48);
    assert(value.storage.beginAuthorization(state));
    assert(value.companion.configurationClosed(
        "error=access_denied&state=" + state));
    assert.equal(value.storage.getAuth().accessToken, "token");
    assert.equal(value.sent.length, 0);
});

test("expired authorization returns reconnect state without an API call", () => {
    const backing = memoryStorage();
    let clock = 5000;
    const storage = authStorage.create(backing, () => clock);
    storage.saveAuth({
        access_token: "old", scope: "daily heartrate", expires_in: 1
    });
    clock = 6000;
    const sent = [];
    const companion = companionModule.create({
        api: {
            fetchRecent: () => assert.fail("expired tokens must not be used"),
            revoke: () => {}
        },
        storage,
        transport: { send: value => sent.push(value) }
    });
    companion.handleRequest(12);
    assert.equal(sent[0][KEYS.STATE], companionModule.STATE.AUTH_REQUIRED);
});
