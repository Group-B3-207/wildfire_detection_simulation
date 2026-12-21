TIMEOUT(18000000);
var File = Java.type("java.io.File");
var FileWriter = Java.type("java.io.FileWriter");
var RANDOM_SEED = sim.getRandomSeed();

var TIMEOUT_MS = 18000000;
let log_file = new File(
    "headless_logs/cooja-" +
    RANDOM_SEED.toString() +
    ".log"
);

let log_writer = new FileWriter(log_file, false);

while (true) {
    let millis = time % 1000000;
    let seconds = time / 1000000;
    let minutes = seconds / 60;
    let hours = minutes / 60;

    let out_str =
        Math.floor(hours).toString() + ":" +
        Math.floor(minutes).toString() + ":" +
        Math.floor(seconds).toString() + ":" +
        Math.floor(millis).toString() +
        "\t" + "ID:" + id +
        "\t" + msg + "\n";

    log_writer.write(out_str);
    log_writer.flush();

    YIELD();
}
