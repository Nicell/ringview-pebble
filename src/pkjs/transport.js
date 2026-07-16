let pebble = null;
let sending = false;
const queue = [];

function init(instance) {
    pebble = instance;
}

function pump() {
    if (!pebble || sending || !queue.length) return;
    const message = queue.shift();
    sending = true;
    pebble.sendAppMessage(message, function () {
        sending = false;
        pump();
    }, function () {
        sending = false;
        console.log("RingView AppMessage delivery failed");
        pump();
    });
}

function send(message) {
    queue.push(message);
    pump();
}

module.exports = { init, send };
