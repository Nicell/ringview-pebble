const test = require("node:test");
const assert = require("node:assert/strict");

const summary = require("../src/pkjs/summary");

test("reduces latest values and anchors histories to each metric", () => {
    const value = summary.reduceHealth({
        sleep: { data: [
            { day: "2026-07-11", score: 70 },
            { day: "2026-07-12", score: 82 }
        ] },
        readiness: { data: [
            { day: "2026-07-13", score: 91,
              temperature_deviation: -0.14 }
        ] },
        activity: { data: [
            { day: "2026-07-12", score: 77, steps: 12345 }
        ] },
        sleepDetail: { data: [
            { day: "2026-07-12", type: "long_sleep",
              total_sleep_duration: 27000, awake_time: 1800,
              rem_sleep_duration: 6000, light_sleep_duration: 15000,
              deep_sleep_duration: 6000 },
            { day: "2026-07-12", type: "sleep",
              total_sleep_duration: 1800 }
        ] },
        stress: { data: [
            { day: "2026-07-13", stress_high: 3600,
              recovery_high: 1800, day_summary: "restored" }
        ] },
        heartRate: { data: [
            { timestamp: "2024-07-03T08:00:00Z", bpm: 61 },
            { timestamp: "2024-07-03T09:00:00Z", bpm: 64 }
        ] }
    }, 1720000000123);
    assert.equal(value.sleepScore, 82);
    assert.equal(value.readinessScore, 91);
    assert.equal(value.activityScore, 77);
    assert.equal(value.temperatureTenths, -1);
    assert.equal(value.steps, 12345);
    assert.equal(value.stressHighMinutes, 60);
    assert.equal(value.recoveryHighMinutes, 30);
    assert.equal(value.stressSummary, 1);
    assert.equal(value.sleepTotalMinutes, 450);
    assert.equal(value.sleepAwakeMinutes, 30);
    assert.equal(value.heartRateBpm, 64);
    assert.equal(value.readinessHistory, "FFFFFFFFFFFF5B");
    assert.equal(value.sleepHistory, "FFFFFFFFFF4652");
    assert.equal(value.activityHistory, "FFFFFFFFFFFF4D");
    assert.equal(value.updatedAt, 1720000000);
    assert.equal(value.dataDay, 20260713);
    assert.equal(value.readinessDay, 20260713);
    assert.equal(value.sleepDay, 20260712);
    assert.equal(value.activityDay, 20260712);
    assert.equal(value.heartRateDay, 20240703);
    assert.equal(value.stressDay, 20260713);
    assert.equal(value.sleepDetailDay, 20260712);
});

test("uses sentinels for missing optional data and rejects invalid scores", () => {
    const value = summary.reduceHealth({
        sleep: { data: [{ day: "bad", score: 90 }] },
        readiness: { data: [] },
        activity: { data: [{ day: "2026-07-13", score: 0 }] }
    }, 10000);
    assert.equal(value.sleepScore, -1);
    assert.equal(value.readinessScore, -1);
    assert.equal(value.activityScore, 0);
    assert.equal(value.heartRateBpm, -1);
    assert.equal(value.temperatureTenths, -32768);
    assert.equal(value.readinessDay, 0);
    assert.equal(value.sleepDay, 0);
    assert.equal(value.activityDay, 20260713);
    assert.equal(value.heartRateDay, 0);
    assert.equal(value.stressDay, 0);
    assert.equal(value.sleepDetailDay, 0);
    assert.equal(value.heartRateHistory,
                 "00".repeat(summary.HEART_RATE_BUCKETS));
    assert.equal(summary.reduceHealth({
        sleep: {}, readiness: {}, activity: {}
    }, 1), null);
});

test("fixed-width encodings remain compact and deterministic", () => {
    assert.equal(summary.encodeBytes([0, 1, 100, null], 255), "000164FF");
    assert.equal(summary.encodeWords([0, 60, 462]), "0000003C01CE");
});
