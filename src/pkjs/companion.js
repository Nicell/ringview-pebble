const KEYS = require("./protocol.generated");
const configBridge = require("./config_bridge");

const STATE = {
    READY: 0,
    NOT_CONNECTED: 1,
    LOADING: 2,
    AUTH_REQUIRED: 3,
    NO_DATA: 4,
    API_ERROR: 5
};

function create(dependencies) {
    const api = dependencies.api;
    const storage = dependencies.storage;
    const transport = dependencies.transport;
    let latestRequestId = 0;

    function message(requestId, state, cached) {
        const value = {};
        value[KEYS.REQUEST_ID] = requestId >>> 0;
        value[KEYS.STATE] = state;
        value[KEYS.HAS_DATA] = cached ? 1 : 0;
        value[KEYS.SLEEP_SCORE] = cached ? cached.sleepScore : -1;
        value[KEYS.READINESS_SCORE] = cached ? cached.readinessScore : -1;
        value[KEYS.ACTIVITY_SCORE] = cached ? cached.activityScore : -1;
        value[KEYS.UPDATED_AT] = cached ? cached.updatedAt : 0;
        value[KEYS.DATA_DAY] = cached ? cached.dataDay : 0;
        value[KEYS.HEART_RATE_BPM] = cached ? cached.heartRateBpm : -1;
        value[KEYS.TEMPERATURE_TENTHS] = cached ? cached.temperatureTenths : -32768;
        value[KEYS.STEPS] = cached ? cached.steps : 0;
        value[KEYS.STRESS_HIGH_MINUTES] = cached ? cached.stressHighMinutes : 0;
        value[KEYS.RECOVERY_HIGH_MINUTES] = cached ? cached.recoveryHighMinutes : 0;
        value[KEYS.STRESS_SUMMARY] = cached ? cached.stressSummary : 0;
        value[KEYS.SLEEP_TOTAL_MINUTES] = cached ? cached.sleepTotalMinutes : 0;
        value[KEYS.SLEEP_AWAKE_MINUTES] = cached ? cached.sleepAwakeMinutes : 0;
        value[KEYS.SLEEP_REM_MINUTES] = cached ? cached.sleepRemMinutes : 0;
        value[KEYS.SLEEP_LIGHT_MINUTES] = cached ? cached.sleepLightMinutes : 0;
        value[KEYS.SLEEP_DEEP_MINUTES] = cached ? cached.sleepDeepMinutes : 0;
        value[KEYS.READINESS_HISTORY] = cached ? cached.readinessHistory : "";
        value[KEYS.SLEEP_HISTORY] = cached ? cached.sleepHistory : "";
        value[KEYS.ACTIVITY_HISTORY] = cached ? cached.activityHistory : "";
        value[KEYS.SLEEP_MINUTES_HISTORY] = cached ? cached.sleepMinutesHistory : "";
        value[KEYS.HEART_RATE_HISTORY] = cached ? cached.heartRateHistory : "";
        value[KEYS.STRESS_HISTORY] = cached ? cached.stressHistory : "";
        value[KEYS.RECOVERY_HISTORY] = cached ? cached.recoveryHistory : "";
        value[KEYS.READINESS_DAY] = cached ? cached.readinessDay : 0;
        value[KEYS.SLEEP_DAY] = cached ? cached.sleepDay : 0;
        value[KEYS.ACTIVITY_DAY] = cached ? cached.activityDay : 0;
        value[KEYS.HEART_RATE_DAY] = cached ? cached.heartRateDay : 0;
        value[KEYS.STRESS_DAY] = cached ? cached.stressDay : 0;
        value[KEYS.SLEEP_DETAIL_DAY] = cached ? cached.sleepDetailDay : 0;
        return value;
    }

    function handleRequest(requestId) {
        requestId = requestId >>> 0;
        if (!requestId) return;
        latestRequestId = requestId;
        const auth = storage.getAuth();
        const cached = storage.getCache();
        if (auth.status === "missing") {
            transport.send(message(requestId, STATE.NOT_CONNECTED, cached));
            return;
        }
        if (auth.status !== "ready") {
            transport.send(message(requestId, STATE.AUTH_REQUIRED, cached));
            return;
        }
        api.fetchRecent(auth.accessToken, function (error, result) {
            if (requestId !== latestRequestId) return;
            if (error) {
                if (error.kind === "auth") {
                    storage.markRejected();
                    transport.send(message(requestId, STATE.AUTH_REQUIRED,
                                           storage.getCache()));
                } else {
                    transport.send(message(requestId, STATE.API_ERROR,
                                           storage.getCache()));
                }
                return;
            }
            if (!result) {
                storage.clearCache();
                transport.send(message(requestId, STATE.NO_DATA, null));
                return;
            }
            storage.saveCache(result);
            transport.send(message(requestId, STATE.READY, result));
        });
    }

    function sendReady(forceRefresh) {
        const ready = {};
        ready[KEYS.READY] = forceRefresh ? 2 : 1;
        transport.send(ready);
    }

    function configurationClosed(response) {
        const value = configBridge.parseResponse(response);
        if (!value) return false;
        // Invalidate any network callback that started under the previous
        // authorization before changing or deleting credentials.
        latestRequestId = 0;
        if (value.action === "oauth" || value.action === "oauth_error") {
            if (!storage.consumeAuthorizationState(value.state)) return false;
            if (value.action === "oauth_error") return true;
            if (String(value.token_type || "").toLowerCase() !== "bearer" ||
                !storage.saveAuth(value))
                return false;
            sendReady(true);
            return true;
        }
        if (value.action !== "disconnect") return false;
        const auth = storage.getAuth();
        storage.clearAll();
        sendReady(true);
        if (auth.accessToken)
            api.revoke(auth.accessToken, function (failed) {
                if (failed) console.log("RingView token revocation could not be confirmed");
            });
        return true;
    }

    return { configurationClosed, handleRequest, sendReady };
}

module.exports = { STATE, create };
