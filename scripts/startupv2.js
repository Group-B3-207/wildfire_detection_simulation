load("scripts/utility/modify_mote.js");
load("scripts/utility/globals.js");
load("scripts/utility/add_mote.js");
load("scripts/utility/random.js");

/*structure for windows users (everyone except martin) to run the script with wsl
load("/home/susu/wildfire_detection_simulation/scripts/utility/modify_mote.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/globals.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/add_mote.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/random.js");
*/
//Timeout in simulation milliseconds, breaks if not constant number, so no * +, or variable
TIMEOUT(3600000);
var TIMEOUT_MS = 3600000;
var BASE_STATION_AMOUNT = 9;
var SENSOR_AMOUNT = 40;

var DISTANCE_BETWEEN_BASE = TX_DISTANCE - 5
var MIN_DISTANCE = 10;

var MAX_PR_ROW = 3;

var CENTER_CORD = { x: 0, y: 0, type: 0 };

var RANDOM_OFFSET_X = TX_DISTANCE - 10;
var RANDOM_OFFSET_Y = TX_DISTANCE - 10;

var MAX_ATTEMPTS = 100;

//If malicious, then the chance that each occurs 
var SINKHOLE_CHANCE = 0.00;

//Cannot be both. Tested via generaing number between 0 and 1. 
//If num < blackhole, then blackhole 
//If blackhole < num < blackhole + selective, then selective 
//If blackhole + selective < num, then none 
//I.e. Selective is 0.3, blackhole is 0.2, num is 0.4, then selective as 0.2 < 0.4 < (0.2 + 0.3)
//Blackhole is returned first, so lets say blackhole 1.0, selective 1.0, then always blackhole
var SELECTIVE_FORWARDING_CHANCE = 0.00;
var BLACKHOLE_CHANCE = 0.00;
//

function get_mote_distance(mote1, mote2) {
    return Math.sqrt(Math.pow(mote1.x - mote2.x, 2) + Math.pow(mote1.y - mote2.y, 2));
}

function mote_in_range(mote1, mote2, min_distance) {
    return get_mote_distance(mote1, mote2) < min_distance;
}

function mote_in_range_of_motes(mote, motes, min_distance) {
    for (var i = 0; i < motes.length; i++) {
        if (mote_in_range(mote, motes[i], min_distance)) {
            return true;
        }
    }
    return false;
}

function generate_random_mote_cordinate(rng, minX, minY, maxX, maxY) {
    var x = gen_range(rng, minX, maxX);
    var y = gen_range(rng, minY, maxY);
    return { x: x, y: y }
}


function is_sinkhole_active(rng, malicious_chance) {
    return gen_random(rng) < malicious_chance;
}

function is_forwarding_active(rng, blackhole_chance, selective_forwarding_chance) {
    var ran_num = gen_random(rng);
    if (ran_num < blackhole_chance) {
        return FORWARDING_BLACKHOLE_INDEX;
    }
    if (ran_num < blackhole_chance + selective_forwarding_chance) {
        return FORWARDING_SELECTIVE_INDEX;
    }
    return FORWARDING_NONE_INDEX;
}

function gen_malicious_actives(rng) {
    return { sinkhole: is_sinkhole_active(rng, SINKHOLE_CHANCE), forwarding: is_forwarding_active(rng, BLACKHOLE_CHANCE, SELECTIVE_FORWARDING_CHANCE) };
}


function main() {
    log.log("Random seed: " + RANDOM_SEED.toString() + "\n");
    var mote_types = load_base_motes();
    var placed_motes = [];

    var rng = construct_rng(RANDOM_SEED);

    add_mote_simulation(mote_types.central, CENTER_CORD)
    placed_motes.push(CENTER_CORD)


    //Remove dummy mote 
    sim.removeMote(sim.getMotes()[0]);

    var grid_width = (MAX_PR_ROW - 1) * DISTANCE_BETWEEN_BASE
    var grid_height = DISTANCE_BETWEEN_BASE * (Math.ceil(BASE_STATION_AMOUNT / MAX_PR_ROW) - 1)
    var start_x = CENTER_CORD.x - grid_width / 2.0;
    var start_y = CENTER_CORD.y - grid_height / 2.0;


    var remaining_base_stations = BASE_STATION_AMOUNT;
    for (var y = 0; y < Math.ceil(BASE_STATION_AMOUNT / MAX_PR_ROW); y++) {
        var to_add = Math.min(remaining_base_stations, MAX_PR_ROW);
        for (var x = 0; x < to_add; x++) {
            var mote_cord = { x: start_x + x * DISTANCE_BETWEEN_BASE, y: start_y + y * DISTANCE_BETWEEN_BASE };
            if (mote_cord.x === CENTER_CORD.x && mote_cord.y === CENTER_CORD.y) {
                mote_cord.y += DISTANCE_BETWEEN_BASE / 2;
            }
            mote_cord["type"] = 1;
            add_mote_simulation(mote_types.base, mote_cord, gen_malicious_actives(rng));
            placed_motes.push(mote_cord);

        }
        remaining_base_stations -= to_add;
    }
    var placed_sensor_amount = 0;
    for (var i = 0; i < SENSOR_AMOUNT; i++) {
        var attempts = 0;
        while (attempts < MAX_ATTEMPTS) {
            var random_cord = generate_random_mote_cordinate(
                rng,
                start_x - RANDOM_OFFSET_X,
                start_y - RANDOM_OFFSET_Y,
                start_x + grid_width + RANDOM_OFFSET_X,
                start_y + grid_height + RANDOM_OFFSET_Y);

            random_cord["type"] = 2;
            var in_central_range = mote_in_range(random_cord, CENTER_CORD, TX_DISTANCE);
            var in_min_range = mote_in_range_of_motes(random_cord, placed_motes, MIN_DISTANCE);
            if (!(in_central_range || in_min_range)) {
                add_mote_simulation(mote_types.sensor, random_cord, gen_malicious_actives(rng));
                placed_motes.push(random_cord);
                placed_sensor_amount += 1;
                break;
            }
            attempts += 1;
        }
    }

    log.log("Missing sensor amount: ");
    log.log(SENSOR_AMOUNT - placed_sensor_amount);
    log.log("\n");

    finalize_registry();

    /* structure for windows users (everyone except martin) to run the script with wsl
    var LOG_DIR = "/home/susu/wildfire_detection_simulation/headless_logs/";
    */
    log.log("Finalized registry\n");
    
    /*
    let log_file = new File(LOG_DIR + RANDOM_SEED.toString() + ".log");
    */
    let log_file = new File("headless_logs/cooja-" + RANDOM_SEED.toString() + ".log");
    let log_writer = new FileWriter(log_file, false);

    /*
    let info_log_file = new File(LOG_DIR + RANDOM_SEED.toString() + ".log");
    */
    let info_log_file = new File("headless_logs/cooja-info-" + RANDOM_SEED.toString() + ".log");
    let info_log_writer = new FileWriter(info_log_file, false);


    info_log_writer.write(`timeout_ms: ${TIMEOUT_MS}\n`);
    info_log_writer.flush();
    info_log_writer.write(`total_placed: ${total_motes}\n`);
    info_log_writer.flush();
    info_log_writer.write(`missed_sensors: ${SENSOR_AMOUNT - placed_sensor_amount}\n`);
    info_log_writer.flush();
    info_log_writer.write(`base_amount: ${BASE_STATION_AMOUNT}\n`);
    info_log_writer.flush();
    info_log_writer.write(`sensor_amount: ${SENSOR_AMOUNT}\n`);
    info_log_writer.flush();
    info_log_writer.write(`min_distance: ${MIN_DISTANCE}\n`);
    info_log_writer.flush();
    info_log_writer.write(`max_pr_row: ${MAX_PR_ROW}\n`);
    info_log_writer.flush();
    info_log_writer.write(`sinkhole_chance: ${SINKHOLE_CHANCE}\n`);
    info_log_writer.flush();
    info_log_writer.write(`selective_forwarding_chance: ${SELECTIVE_FORWARDING_CHANCE}\n`);
    info_log_writer.flush();
    info_log_writer.write(`blackhole_chance: ${BLACKHOLE_CHANCE}\n`);
    info_log_writer.flush();
    for (let i = 0; i < placed_motes.length; i++) {
        let m = placed_motes[i];
        let out_str = `ID: ${i + 1} Type: ${m.type} X:${m.x} Y:${m.y}\n`;
        info_log_writer.write(out_str);
        info_log_writer.flush();
    }


    while (true) {
        let millis = time % 1000000;
        let seconds = time / 1000000;
        let minutes = seconds / 60;
        let hours = minutes / 60;
        let out_str = Math.floor(hours).toString() + ":" + Math.floor(minutes).toString() + ":" + Math.floor(seconds).toString() + ":" + Math.floor(millis).toString() + "\t" + "ID:" + id + "\t" + msg + "\n";
        log_writer.write(out_str);
        log_writer.flush();
        YIELD();
    }

}

main()
