const HISTORY_DAYS = 7;
const HEART_RATE_BUCKETS = 48;

function validDay(value) {
    return /^\d{4}-\d{2}-\d{2}$/.test(String(value || ""));
}

function documents(payload) {
    return payload && Array.isArray(payload.data) ? payload.data : [];
}

function integer(value, minimum, maximum) {
    value = Number(value);
    return isFinite(value) && Math.floor(value) === value &&
        value >= minimum && value <= maximum ? value : null;
}

function scoreDocument(document) {
    const score = integer(document && document.score, 0, 100);
    const day = document && String(document.day || "");
    return validDay(day) && score !== null ? { day, score, document } : null;
}

function latest(payload) {
    let selected = null;
    documents(payload).forEach(function (document) {
        const value = scoreDocument(document);
        if (value && (!selected || value.day > selected.day)) selected = value;
    });
    return selected;
}

function encodeDay(day) {
    return day ? Number(day.replace(/-/g, "")) : 0;
}

function dayOffset(day, offset) {
    const parts = day.split("-").map(Number);
    const value = new Date(Date.UTC(parts[0], parts[1] - 1, parts[2] + offset));
    const month = value.getUTCMonth() + 1;
    const date = value.getUTCDate();
    return value.getUTCFullYear() + "-" +
        (month < 10 ? "0" : "") + month + "-" +
        (date < 10 ? "0" : "") + date;
}

function daysEndingAt(day) {
    const result = [];
    for (let index = HISTORY_DAYS - 1; index >= 0; index--)
        result.push(dayOffset(day, -index));
    return result;
}

function hexByte(value) {
    return (value + 256).toString(16).slice(-2).toUpperCase();
}

function hexWord(value) {
    return (value + 65536).toString(16).slice(-4).toUpperCase();
}

function encodeBytes(values, missing) {
    return values.map(function (value) {
        return hexByte(value === null || value === undefined ? missing : value);
    }).join("");
}

function encodeWords(values) {
    return values.map(function (value) {
        return hexWord(value === null || value === undefined ? 0 : value);
    }).join("");
}

function scoreMap(payload) {
    const result = {};
    documents(payload).forEach(function (document) {
        const value = scoreDocument(document);
        if (value) result[value.day] = value.score;
    });
    return result;
}

function scoreHistory(payload, days) {
    const values = scoreMap(payload);
    return encodeBytes(days.map(day => values[day] === undefined ? null : values[day]), 255);
}

function latestScoreHistory(payload) {
    const newest = latest(payload);
    if (!newest) return encodeBytes(Array(HISTORY_DAYS).fill(null), 255);
    return scoreHistory(payload, daysEndingAt(newest.day));
}

function secondsToMinutes(value) {
    value = Number(value);
    return isFinite(value) && value >= 0 ? Math.round(value / 60) : 0;
}

function mainSleepByDay(payload) {
    const result = {};
    documents(payload).forEach(function (document) {
        const day = String(document && document.day || "");
        const duration = integer(document && document.total_sleep_duration,
                                 0, 24 * 60 * 60);
        const type = String(document && document.type || "");
        if (!validDay(day) || duration === null || type === "deleted" ||
            type === "rest") return;
        if (!result[day] || duration > result[day].total_sleep_duration)
            result[day] = document;
    });
    return result;
}

function latestDay(payloads) {
    let result = "";
    [payloads.sleep, payloads.readiness, payloads.activity,
     payloads.stress, payloads.sleepDetail].forEach(function (payload) {
        documents(payload).forEach(function (document) {
            const day = String(document && document.day || "");
            if (validDay(day) && day > result) result = day;
        });
    });
    return result;
}

function latestStress(payload) {
    let selected = null;
    documents(payload).forEach(function (document) {
        const day = String(document && document.day || "");
        if (validDay(day) && (!selected || day > selected.day))
            selected = document;
    });
    return selected;
}

function stressSummary(value) {
    return { restored: 1, normal: 2, stressful: 3 }[String(value || "")] || 0;
}

function stressHistory(payload, days, field) {
    const values = {};
    documents(payload).forEach(function (document) {
        const day = String(document && document.day || "");
        if (validDay(day)) values[day] = secondsToMinutes(document[field]);
    });
    return encodeWords(days.map(day => values[day] || 0));
}

function sleepDetails(payload, days) {
    const byDay = mainSleepByDay(payload);
    const latestDay = Object.keys(byDay).sort().pop() || "";
    const latest = latestDay ? byDay[latestDay] : null;
    return {
        latest,
        day: latestDay,
        history: encodeWords(days.map(function (day) {
            return byDay[day] ? secondsToMinutes(byDay[day].total_sleep_duration) : 0;
        }))
    };
}

function localDay(value) {
    const date = new Date(value);
    if (!isFinite(date.getTime())) return "";
    const month = date.getMonth() + 1;
    const day = date.getDate();
    return date.getFullYear() + "-" + (month < 10 ? "0" : "") + month +
        "-" + (day < 10 ? "0" : "") + day;
}

function heartRate(payload, fetchedAt) {
    const sums = Array(HEART_RATE_BUCKETS).fill(0);
    const counts = Array(HEART_RATE_BUCKETS).fill(0);
    const targetDay = localDay(fetchedAt);
    let latestValue = null;
    let latestTimestamp = 0;
    documents(payload).forEach(function (document) {
        const bpm = integer(document && document.bpm, 20, 240);
        const timestamp = Date.parse(document && document.timestamp);
        if (bpm === null || !isFinite(timestamp)) return;
        if (timestamp > latestTimestamp) {
            latestTimestamp = timestamp;
            latestValue = bpm;
        }
        const date = new Date(timestamp);
        if (localDay(date) !== targetDay) return;
        const bucket = date.getHours() * 2 + (date.getMinutes() >= 30 ? 1 : 0);
        sums[bucket] += bpm;
        counts[bucket]++;
    });
    return {
        latest: latestValue === null ? -1 : latestValue,
        day: latestTimestamp ? localDay(latestTimestamp) : "",
        history: encodeBytes(sums.map(function (sum, index) {
            return counts[index] ? Math.round(sum / counts[index]) : 0;
        }), 0)
    };
}

function reduceHealth(payloads, fetchedAt) {
    const sleep = latest(payloads.sleep);
    const readiness = latest(payloads.readiness);
    const activity = latest(payloads.activity);
    const available = [sleep, readiness, activity].filter(Boolean);
    if (!available.length) return null;
    const dataDay = latestDay(payloads);
    const days = daysEndingAt(dataDay);
    const detailedSleep = sleepDetails(payloads.sleepDetail, days);
    const stress = latestStress(payloads.stress);
    const heart = heartRate(payloads.heartRate, fetchedAt);
    const readinessTemperature = readiness ?
        Number(readiness.document.temperature_deviation) : NaN;
    return {
        sleepScore: sleep ? sleep.score : -1,
        readinessScore: readiness ? readiness.score : -1,
        activityScore: activity ? activity.score : -1,
        heartRateBpm: heart.latest,
        temperatureTenths: isFinite(readinessTemperature) ?
            Math.round(readinessTemperature * 10) : -32768,
        steps: activity ? integer(activity.document.steps, 0, 10000000) || 0 : 0,
        stressHighMinutes: stress ? secondsToMinutes(stress.stress_high) : 0,
        recoveryHighMinutes: stress ? secondsToMinutes(stress.recovery_high) : 0,
        stressSummary: stress ? stressSummary(stress.day_summary) : 0,
        sleepTotalMinutes: detailedSleep.latest ?
            secondsToMinutes(detailedSleep.latest.total_sleep_duration) : 0,
        sleepAwakeMinutes: detailedSleep.latest ?
            secondsToMinutes(detailedSleep.latest.awake_time) : 0,
        sleepRemMinutes: detailedSleep.latest ?
            secondsToMinutes(detailedSleep.latest.rem_sleep_duration) : 0,
        sleepLightMinutes: detailedSleep.latest ?
            secondsToMinutes(detailedSleep.latest.light_sleep_duration) : 0,
        sleepDeepMinutes: detailedSleep.latest ?
            secondsToMinutes(detailedSleep.latest.deep_sleep_duration) : 0,
        // Oura's daily documents do not necessarily arrive together. Anchor
        // each score history to that metric's latest document so a newer
        // Readiness score does not turn the last Activity bar into a blank.
        readinessHistory: latestScoreHistory(payloads.readiness),
        sleepHistory: latestScoreHistory(payloads.sleep),
        activityHistory: latestScoreHistory(payloads.activity),
        sleepMinutesHistory: detailedSleep.history,
        heartRateHistory: heart.history,
        stressHistory: stressHistory(payloads.stress, days, "stress_high"),
        recoveryHistory: stressHistory(payloads.stress, days, "recovery_high"),
        updatedAt: Math.floor(fetchedAt / 1000),
        dataDay: encodeDay(dataDay),
        readinessDay: encodeDay(readiness && readiness.day),
        sleepDay: encodeDay(sleep && sleep.day),
        activityDay: encodeDay(activity && activity.day),
        heartRateDay: encodeDay(heart.day),
        stressDay: encodeDay(stress && stress.day),
        sleepDetailDay: encodeDay(detailedSleep.day)
    };
}

module.exports = {
    HEART_RATE_BUCKETS,
    HISTORY_DAYS,
    encodeBytes,
    encodeDay,
    encodeWords,
    latest,
    reduceDaily: reduceHealth,
    reduceHealth
};
