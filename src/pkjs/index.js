const authStorage = require("./auth_storage");
const companionModule = require("./companion");
const configPage = require("./config_page");
const KEYS = require("./protocol.generated");
const oauth = require("./oauth");
const ouraApi = require("./oura_api");
const transport = require("./transport");

const STATE_COUNTER_KEY = "ringview.oauth.state_counter";

function nextStateCounter(store) {
    const previous = parseInt(store.getItem(STATE_COUNTER_KEY), 10);
    const next = Number.isFinite(previous) && previous > 0 ? previous + 1 : 1;
    store.setItem(STATE_COUNTER_KEY, String(next));
    return next;
}

function createAuthorizationState(pebble, store, cryptoObject) {
    if (cryptoObject && typeof cryptoObject.getRandomValues === "function")
        return oauth.randomState(cryptoObject);
    console.log("RingView using platform-seeded OAuth state generation");
    return oauth.platformSeededState(
        pebble.getAccountToken(),
        pebble.getWatchToken(),
        nextStateCounter(store),
        Date.now(),
        Math.random());
}

function payloadValue(payload, name, key) {
    return payload[name] !== undefined ? payload[name] : payload[key];
}

if (typeof Pebble !== "undefined") {
    const storage = authStorage.create(localStorage);
    const api = ouraApi.create();
    transport.init(Pebble);
    const companion = companionModule.create({
        api,
        storage,
        transport
    });

    Pebble.addEventListener("ready", function () {
        console.log("RingView phone companion ready");
        companion.sendReady();
    });

    Pebble.addEventListener("appmessage", function (event) {
        const requestId = payloadValue(event.payload, "REQUEST_ID",
                                       KEYS.REQUEST_ID) >>> 0;
        if (requestId) companion.handleRequest(requestId);
    });

    Pebble.addEventListener("showConfiguration", function () {
        const auth = storage.getAuth();
        let settingsStage = "secure randomness";
        try {
            const cryptoObject = window.crypto || window.msCrypto;
            const state = createAuthorizationState(Pebble, localStorage, cryptoObject);
            settingsStage = "authorization state storage";
            if (!storage.beginAuthorization(state)) throw new Error("state storage failed");
            settingsStage = "settings page generation";
            const pageUrl = configPage.page(auth, state);
            settingsStage = "settings page opening";
            Pebble.openURL(pageUrl);
        } catch (error) {
            console.log("RingView settings failed during " + settingsStage);
            Pebble.openURL(configPage.errorPage(
                "Settings failed during " + settingsStage + "."));
        }
    });

    Pebble.addEventListener("webviewclosed", function (event) {
        companion.configurationClosed(event && event.response);
    });
}

module.exports = { createAuthorizationState, nextStateCounter, payloadValue };
