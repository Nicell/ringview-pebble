const TOKEN_KEY = "ringview.auth.access_token";
const SCOPES_KEY = "ringview.auth.scopes";
const EXPIRES_KEY = "ringview.auth.expires_at";
const REJECTED_KEY = "ringview.auth.rejected";
const CACHE_KEY = "ringview.cache.summary";
const OAUTH_STATE_KEY = "ringview.oauth.state";
const OAUTH_STARTED_KEY = "ringview.oauth.started_at";
const OAUTH_STATE_TTL_MS = 15 * 60 * 1000;

function create(storage, now) {
    now = now || function () { return Date.now(); };

    function grantedScope(scopes, name) {
        const expression = new RegExp("(^|[^a-z])" + name + "([^a-z]|$)", "i");
        return expression.test(String(scopes || ""));
    }

    function grantedRequired(scopes) {
        return grantedScope(scopes, "daily") &&
            grantedScope(scopes, "heartrate");
    }

    function beginAuthorization(state) {
        if (!/^[a-f0-9]{48}$/.test(String(state || ""))) return false;
        storage.setItem(OAUTH_STATE_KEY, state);
        storage.setItem(OAUTH_STARTED_KEY, String(now()));
        return true;
    }

    function consumeAuthorizationState(returnedState) {
        const expected = storage.getItem(OAUTH_STATE_KEY) || "";
        const startedAt = Number(storage.getItem(OAUTH_STARTED_KEY)) || 0;
        storage.removeItem(OAUTH_STATE_KEY);
        storage.removeItem(OAUTH_STARTED_KEY);
        const returned = String(returnedState || "");
        if (!expected || !returned || expected.length !== returned.length ||
            !startedAt || now() - startedAt > OAUTH_STATE_TTL_MS ||
            now() < startedAt)
            return false;
        let difference = 0;
        for (let index = 0; index < expected.length; index++)
            difference |= expected.charCodeAt(index) ^ returned.charCodeAt(index);
        return difference === 0;
    }

    function saveAuth(result) {
        const lifetime = Number(result && result.expires_in);
        if (!result || typeof result.access_token !== "string" ||
            !result.access_token || !grantedRequired(result.scope) ||
            !isFinite(lifetime) || lifetime <= 0)
            return false;
        storage.setItem(TOKEN_KEY, result.access_token);
        storage.setItem(SCOPES_KEY, String(result.scope));
        storage.setItem(EXPIRES_KEY,
                        String(now() + Math.floor(lifetime * 1000)));
        storage.removeItem(REJECTED_KEY);
        return true;
    }

    function getAuth() {
        const token = storage.getItem(TOKEN_KEY);
        const scopes = storage.getItem(SCOPES_KEY) || "";
        const expiresAt = Number(storage.getItem(EXPIRES_KEY)) || 0;
        if (!token) return { status: "missing", scopes: scopes, expiresAt: expiresAt };
        if (!grantedRequired(scopes))
            return { status: "rejected", accessToken: token,
                     scopes: scopes, expiresAt: expiresAt };
        if (storage.getItem(REJECTED_KEY) === "1")
            return { status: "rejected", accessToken: token,
                     scopes: scopes, expiresAt: expiresAt };
        if (!expiresAt || now() >= expiresAt)
            return { status: "expired", accessToken: token,
                     scopes: scopes, expiresAt: expiresAt };
        return { status: "ready", accessToken: token,
                 scopes: scopes, expiresAt: expiresAt };
    }

    function markRejected() {
        if (storage.getItem(TOKEN_KEY)) storage.setItem(REJECTED_KEY, "1");
    }

    function cacheValid(value) {
        if (!value || !value.updatedAt || !value.dataDay) return false;
        const scores = [value.sleepScore, value.readinessScore,
                        value.activityScore];
        const scalarValid = typeof value.heartRateBpm === "number" &&
            value.heartRateBpm >= -1 && value.heartRateBpm <= 240 &&
            typeof value.temperatureTenths === "number" &&
            value.temperatureTenths >= -32768 && value.temperatureTenths <= 500 &&
            typeof value.steps === "number" && value.steps >= 0 &&
            typeof value.stressHighMinutes === "number" &&
            value.stressHighMinutes >= 0 &&
            typeof value.recoveryHighMinutes === "number" &&
            value.recoveryHighMinutes >= 0 &&
            typeof value.stressSummary === "number" &&
            value.stressSummary >= 0 && value.stressSummary <= 3;
        const historiesValid = /^[0-9A-F]{14}$/.test(value.readinessHistory || "") &&
            /^[0-9A-F]{14}$/.test(value.sleepHistory || "") &&
            /^[0-9A-F]{14}$/.test(value.activityHistory || "") &&
            /^[0-9A-F]{28}$/.test(value.sleepMinutesHistory || "") &&
            /^[0-9A-F]{96}$/.test(value.heartRateHistory || "") &&
            /^[0-9A-F]{28}$/.test(value.stressHistory || "") &&
            /^[0-9A-F]{28}$/.test(value.recoveryHistory || "");
        const days = [value.readinessDay, value.sleepDay, value.activityDay,
                      value.heartRateDay, value.stressDay,
                      value.sleepDetailDay];
        const daysValid = days.every(function (day) {
            if (day === 0) return true;
            if (typeof day !== "number" || !isFinite(day) ||
                Math.floor(day) !== day) return false;
            const text = String(day);
            if (!/^20\d{6}$/.test(text)) return false;
            const year = Number(text.slice(0, 4));
            const month = Number(text.slice(4, 6));
            const date = Number(text.slice(6, 8));
            const parsed = new Date(Date.UTC(year, month - 1, date));
            return parsed.getUTCFullYear() === year &&
                parsed.getUTCMonth() === month - 1 &&
                parsed.getUTCDate() === date;
        });
        const scoredDaysPresent = (value.readinessScore < 0 || value.readinessDay) &&
            (value.sleepScore < 0 || value.sleepDay) &&
            (value.activityScore < 0 || value.activityDay) &&
            (value.heartRateBpm < 0 || value.heartRateDay);
        return scalarValid && historiesValid && daysValid && scoredDaysPresent &&
            scores.some(function (score) { return score >= 0; }) &&
            scores.every(function (score) {
                return typeof score === "number" && isFinite(score) &&
                    Math.floor(score) === score && score >= -1 && score <= 100;
            });
    }

    function saveCache(value) {
        if (cacheValid(value)) storage.setItem(CACHE_KEY, JSON.stringify(value));
    }

    function getCache() {
        try {
            const value = JSON.parse(storage.getItem(CACHE_KEY) || "null");
            return cacheValid(value) ? value : null;
        } catch (error) {
            return null;
        }
    }

    function clearCache() {
        storage.removeItem(CACHE_KEY);
    }

    function clearAll() {
        [TOKEN_KEY, SCOPES_KEY, EXPIRES_KEY, REJECTED_KEY, CACHE_KEY,
         OAUTH_STATE_KEY, OAUTH_STARTED_KEY]
            .forEach(function (key) { storage.removeItem(key); });
    }

    return {
        beginAuthorization,
        clearAll,
        clearCache,
        consumeAuthorizationState,
        getAuth,
        getCache,
        markRejected,
        saveAuth,
        saveCache
    };
}

module.exports = { create };
