const test = require("node:test");
const assert = require("node:assert/strict");

const authStorage = require("../src/pkjs/auth_storage");
const { healthFixture } = require("./health_fixture");

function memoryStorage() {
    const values = new Map();
    return {
        getItem: key => values.has(key) ? values.get(key) : null,
        setItem: (key, value) => values.set(key, String(value)),
        removeItem: key => values.delete(key),
        values
    };
}

test("stores required auth and calculates absolute expiration", () => {
    const backing = memoryStorage();
    const storage = authStorage.create(backing, () => 1000000);
    assert.equal(storage.saveAuth({
        access_token: "private-token",
        scope: "daily heartrate",
        expires_in: 2592000
    }), true);
    const auth = storage.getAuth();
    assert.equal(auth.status, "ready");
    assert.equal(auth.expiresAt, 2593000000);
    assert.equal(auth.accessToken, "private-token");
});

test("accepts Oura's namespaced required scope spelling", () => {
    const backing = memoryStorage();
    const storage = authStorage.create(backing, () => 1000);
    assert(storage.saveAuth({
        access_token: "private-token",
        scope: "extapi:daily:read extapi:heartrate:read",
        expires_in: 2592000
    }));
    assert.equal(storage.getAuth().status, "ready");
});

test("rejects either missing scope and reports expired credentials", () => {
    const backing = memoryStorage();
    let clock = 1000;
    const storage = authStorage.create(backing, () => clock);
    assert.equal(storage.saveAuth({
        access_token: "token", scope: "heartrate", expires_in: 60
    }), false);
    assert.equal(storage.getAuth().status, "missing");
    assert.equal(storage.saveAuth({
        access_token: "token", scope: "daily", expires_in: 60
    }), false);
    assert(storage.saveAuth({
        access_token: "token", scope: "daily heartrate", expires_in: 1
    }));
    clock = 2000;
    assert.equal(storage.getAuth().status, "expired");
});

test("disconnect deletion clears auth and cached health values", () => {
    const backing = memoryStorage();
    const storage = authStorage.create(backing, () => 0);
    storage.saveAuth({
        access_token: "token", scope: "daily heartrate", expires_in: 30
    });
    storage.saveCache(healthFixture());
    storage.beginAuthorization("f".repeat(48));
    storage.clearAll();
    assert.equal(storage.getAuth().status, "missing");
    assert.equal(storage.getCache(), null);
    assert.equal(backing.values.size, 0);
});

test("rejects legacy or inconsistent caches without per-metric dates", () => {
    const backing = memoryStorage();
    const storage = authStorage.create(backing, () => 0);
    storage.saveCache(healthFixture({ readinessDay: 0 }));
    assert.equal(storage.getCache(), null);
    storage.saveCache(healthFixture({ sleepDay: 20260229 }));
    assert.equal(storage.getCache(), null);
});
