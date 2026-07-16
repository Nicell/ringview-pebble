const summary = require("./summary");

const API_ROOT = "https://api.ouraring.com";
// Fetch one spare calendar day so a metric that has not published today's
// daily document can still supply seven complete, recent scores.
const RECENT_DAYS = 8;

function localDate(value) {
    const year = value.getFullYear();
    const monthValue = value.getMonth() + 1;
    const dateValue = value.getDate();
    const month = monthValue < 10 ? "0" + monthValue : String(monthValue);
    const day = dateValue < 10 ? "0" + dateValue : String(dateValue);
    return year + "-" + month + "-" + day;
}

function create(xhrFactory, now) {
    xhrFactory = xhrFactory || function () { return new XMLHttpRequest(); };
    now = now || function () { return Date.now(); };

    function recentQuery(fields) {
        const end = new Date(now());
        const start = new Date(end.getTime());
        start.setDate(start.getDate() - (RECENT_DAYS - 1));
        return "?start_date=" + encodeURIComponent(localDate(start)) +
               "&end_date=" + encodeURIComponent(localDate(end)) +
               "&fields=" + encodeURIComponent(fields);
    }

    function heartRateQuery() {
        const end = new Date(now());
        const start = new Date(end.getFullYear(), end.getMonth(), end.getDate());
        return "?start_datetime=" + encodeURIComponent(start.toISOString()) +
            "&end_datetime=" + encodeURIComponent(end.toISOString()) +
            "&fields=" + encodeURIComponent("timestamp,bpm,source");
    }

    function getJson(path, query, token, callback) {
        const request = xhrFactory();
        request.open("GET", API_ROOT + path + query, true);
        request.setRequestHeader("Authorization", "Bearer " + token);
        request.timeout = 15000;
        request.onload = function () {
            if (request.status === 401 || request.status === 403) {
                callback({ kind: "auth", status: request.status });
                return;
            }
            if (request.status < 200 || request.status >= 300) {
                callback({ kind: "api", status: request.status });
                return;
            }
            try {
                callback(null, JSON.parse(request.responseText));
            } catch (error) {
                callback({ kind: "api", status: request.status });
            }
        };
        request.onerror = request.ontimeout = function () {
            callback({ kind: "api", status: 0 });
        };
        request.send();
    }

    function fetchRecent(token, callback) {
        const endpoints = {
            sleep: {
                path: "/v2/usercollection/daily_sleep",
                query: recentQuery("day,score")
            },
            readiness: {
                path: "/v2/usercollection/daily_readiness",
                query: recentQuery("day,score,temperature_deviation")
            },
            activity: {
                path: "/v2/usercollection/daily_activity",
                query: recentQuery("day,score,steps")
            },
            sleepDetail: {
                path: "/v2/usercollection/sleep",
                query: recentQuery("day,type,total_sleep_duration,awake_time,rem_sleep_duration,light_sleep_duration,deep_sleep_duration")
            },
            stress: {
                path: "/v2/usercollection/daily_stress",
                query: recentQuery("day,stress_high,recovery_high,day_summary")
            },
            heartRate: {
                path: "/v2/usercollection/heartrate",
                query: heartRateQuery()
            }
        };
        const payloads = {};
        let remaining = Object.keys(endpoints).length;
        let finished = false;
        Object.keys(endpoints).forEach(function (name) {
            const endpoint = endpoints[name];
            getJson(endpoint.path, endpoint.query, token, function (error, payload) {
                if (finished) return;
                if (error) {
                    finished = true;
                    callback(error);
                    return;
                }
                payloads[name] = payload;
                remaining--;
                if (!remaining) {
                    finished = true;
                    callback(null, summary.reduceHealth(payloads, now()));
                }
            });
        });
    }

    function revoke(token, callback) {
        const request = xhrFactory();
        request.open("GET", API_ROOT + "/oauth/revoke?access_token=" +
                     encodeURIComponent(token), true);
        request.timeout = 15000;
        request.onload = function () {
            callback(!((request.status >= 200 && request.status < 300) ||
                       request.status === 401));
        };
        request.onerror = request.ontimeout = function () { callback(true); };
        request.send();
    }

    return { fetchRecent, revoke };
}

module.exports = { API_ROOT, RECENT_DAYS, create, localDate };
