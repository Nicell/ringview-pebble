const test = require("node:test");
const assert = require("node:assert/strict");

const ouraApi = require("../src/pkjs/oura_api");

function harness(clock) {
    const requests = [];
    function factory() {
        const request = {
            headers: {},
            open(method, url) { this.method = method; this.url = url; },
            setRequestHeader(name, value) { this.headers[name] = value; },
            send() {},
            respond(status, body) {
                this.status = status;
                this.responseText = body || "";
                this.onload();
            }
        };
        requests.push(request);
        return request;
    }
    return { api: ouraApi.create(factory, () => clock), requests };
}

function requestFor(value, path) {
    return value.requests.find(request => request.url.includes(path));
}

test("fetches display endpoints and returns compact grounded health data", () => {
    const clock = new Date(2026, 6, 13, 12).getTime();
    const value = harness(clock);
    let result;
    value.api.fetchRecent("private-token", (error, summary) => {
        assert.equal(error, null);
        result = summary;
    });
    assert.equal(value.requests.length, 6);
    value.requests.forEach(request => {
        assert.equal(request.method, "GET");
        assert.equal(request.headers.Authorization, "Bearer private-token");
        assert.doesNotMatch(request.url, /private-token/);
    });
    assert.match(requestFor(value, "/daily_sleep").url,
                 /start_date=2026-07-06/);
    assert.match(requestFor(value, "/daily_sleep").url,
                 /end_date=2026-07-13/);
    assert.match(requestFor(value, "/heartrate").url, /start_datetime=/);

    requestFor(value, "/daily_sleep").respond(200, JSON.stringify({
        data: [{ day: "2026-07-13", score: 80 }]
    }));
    requestFor(value, "/daily_readiness").respond(200, JSON.stringify({
        data: [{ day: "2026-07-13", score: 81,
                 temperature_deviation: 0.12 }]
    }));
    requestFor(value, "/daily_activity").respond(200, JSON.stringify({
        data: [{ day: "2026-07-13", score: 82, steps: 8432 }]
    }));
    requestFor(value, "/usercollection/sleep?").respond(200, JSON.stringify({
        data: [{ day: "2026-07-13", type: "long_sleep",
                 total_sleep_duration: 27720, awake_time: 1920,
                 rem_sleep_duration: 6300, light_sleep_duration: 15600,
                 deep_sleep_duration: 5820 }]
    }));
    requestFor(value, "/daily_stress").respond(200, JSON.stringify({
        data: [{ day: "2026-07-13", stress_high: 8040,
                 recovery_high: 4080, day_summary: "normal" }]
    }));
    requestFor(value, "/heartrate").respond(200, JSON.stringify({ data: [
        { timestamp: new Date(2026, 6, 13, 9).toISOString(), bpm: 64,
          source: "awake" },
        { timestamp: new Date(2026, 6, 13, 11, 30).toISOString(), bpm: 68,
          source: "awake" }
    ] }));

    assert.equal(result.sleepScore, 80);
    assert.equal(result.readinessScore, 81);
    assert.equal(result.activityScore, 82);
    assert.equal(result.heartRateBpm, 68);
    assert.equal(result.temperatureTenths, 1);
    assert.equal(result.steps, 8432);
    assert.equal(result.stressHighMinutes, 134);
    assert.equal(result.recoveryHighMinutes, 68);
    assert.equal(result.stressSummary, 2);
    assert.equal(result.sleepTotalMinutes, 462);
    assert.equal(result.sleepAwakeMinutes, 32);
    assert.equal(result.readinessHistory.length, 14);
    assert.equal(result.sleepMinutesHistory.length, 28);
    assert.equal(result.heartRateHistory.length, 96);
    assert.equal(result.updatedAt, Math.floor(clock / 1000));
    assert.equal(result.dataDay, 20260713);
    assert.equal(result.readinessDay, 20260713);
    assert.equal(result.sleepDay, 20260713);
    assert.equal(result.activityDay, 20260713);
    assert.equal(result.heartRateDay, 20260713);
    assert.equal(result.stressDay, 20260713);
    assert.equal(result.sleepDetailDay, 20260713);
});

test("classifies rejected bearer tokens as authorization failures", () => {
    const value = harness(0);
    let received;
    value.api.fetchRecent("rejected", error => { received = error; });
    value.requests[1].respond(401, "{}");
    assert.deepEqual(received, { kind: "auth", status: 401 });
});

test("revocation uses the documented endpoint and reports completion", () => {
    const value = harness(0);
    let failed;
    value.api.revoke("token with spaces", value => { failed = value; });
    assert.equal(value.requests.length, 1);
    assert.equal(value.requests[0].url,
                 "https://api.ouraring.com/oauth/revoke?access_token=token%20with%20spaces");
    value.requests[0].respond(200, "{}");
    assert.equal(failed, false);
});
