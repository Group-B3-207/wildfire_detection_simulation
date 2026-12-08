TIMEOUT(400000000);

load("scripts/utility/modify_mote.js");
load("scripts/utility/add_mote.js");
load("scripts/utility/globals.js");
load("scripts/utility/random.js");

//Batch mode: the Python runner sets WILDFIRE_CONFIG to the path of a simulation_NNNN.json.
//Without it (GUI), the script behaves as before with the defaults below.
var CONFIG_ENV_VAR = "WILDFIRE_CONFIG";
var PARSE_TAG = "[PARSE]";
var SIM_EVENT_ATTACK = "__SIM ATTACK ";
var SIM_EVENT_END = "__SIM END";
var CENTRAL_SERVER_ID = 1;

var ATTACK_MODE_BY_TYPE = {
    blackhole: AttackModeBlackhole,
    selective_forwarding: AttackModeSelectiveForwarding,
    sinkhole: AttackModeSinkhole
};

function read_config() {
    var path = java.lang.System.getenv(CONFIG_ENV_VAR);
    if (path == null) {
        return null;
    }
    var Files = Java.type("java.nio.file.Files");
    var Paths = Java.type("java.nio.file.Paths");
    var text = new java.lang.String(Files.readAllBytes(Paths.get(path)), "UTF-8");
    return JSON.parse(String(text));
}

var CONFIG = read_config();

var BASE_STATION_AMOUNT = CONFIG ? CONFIG.base_station : 2;
var SENSOR_AMOUNT = CONFIG ? CONFIG.sensors : 1;
var RANDOM_SEED = CONFIG ? CONFIG.seed : 67;

var DISTANCE_BETWEEN_BASE = TX_DISTANCE - 5
var MIN_DISTANCE = 20;
//A new sensor is placed at most this far from a node already placed, so it has a radio neighbour
var MAX_LINK_DISTANCE = TX_DISTANCE * 0.85;

var MAX_PR_ROW = 2;

var CENTER_CORD = { x: 0, y: 0 };

var MAX_ATTEMPTS = 100;

//Only used without a config file (GUI). With a config file the attackers come from the JSON.
//If malicious, then the chance that each occurs
var SINKHOLE_CHANCE = 0.0;

//Cannot be both. Tested via generaing number between 0 and 1.
//If num < blackhole, then blackhole
//If blackhole < num < blackhole + selective, then selective
//If blackhole + selective < num, then none
//I.e. Selective is 0.3, blackhole is 0.2, num is 0.4, then selective as 0.2 < 0.4 < (0.2 + 0.3)
//Blackhole is returned first, so lets say blackhole 1.0, selective 1.0, then always blackhole
var SELECTIVE_FORWARDING_CHANCE = 0.01;
var BLACKHOLE_CHANCE = 0.01;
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

function generate_cordinate_near(rng, anchors) {
    var anchor = anchors[Math.floor(gen_random(rng) * anchors.length)];
    var distance = gen_range(rng, MIN_DISTANCE, MAX_LINK_DISTANCE);
    var angle = gen_range(rng, 0, 2 * Math.PI);
    return { x: anchor.x + distance * Math.cos(angle), y: anchor.y + distance * Math.sin(angle) };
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
    if (CONFIG) {
        return {};
    }
    return { sinkhole: is_sinkhole_active(rng, SINKHOLE_CHANCE), forwarding: is_forwarding_active(rng, BLACKHOLE_CHANCE, SELECTIVE_FORWARDING_CHANCE) };
}


function build_network() {
    var mote_types = load_base_motes();
    var placed_motes = [];
    var anchors = [];

    var rng = construct_rng(RANDOM_SEED);

    //The central server comes from simulacio.csc: Cooja only starts this script when a mote prints its first line.
    //In an empty simulation, create it here as before.
    if (sim.getMoteWithID(CENTRAL_SERVER_ID) == null) {
        add_mote_simulation(mote_types.central, CENTER_CORD)
    } else {
        total_motes = sim.getMotesCount();
    }
    placed_motes.push(CENTER_CORD)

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
            add_mote_simulation(mote_types.base, mote_cord, gen_malicious_actives(rng));
            placed_motes.push(mote_cord);
            anchors.push(mote_cord);
        }
        remaining_base_stations -= to_add;
    }
    var placed_sensor_amount = 0;
    for (var i = 0; i < SENSOR_AMOUNT; i++) {
        var attempts = 0;
        while (attempts < MAX_ATTEMPTS) {
            var random_cord = generate_cordinate_near(rng, anchors);
            var in_central_range = mote_in_range(random_cord, CENTER_CORD, TX_DISTANCE);
            var in_min_range = mote_in_range_of_motes(random_cord, placed_motes, MIN_DISTANCE);
            if (!(in_central_range || in_min_range)) {
                add_mote_simulation(mote_types.sensor, random_cord, gen_malicious_actives(rng));
                placed_motes.push(random_cord);
                anchors.push(random_cord);
                placed_sensor_amount += 1;
                break;
            }
            attempts += 1;
        }
    }
    log.log("[SIM] sensors placed: " + placed_sensor_amount + " of " + SENSOR_AMOUNT + "\n");
    return placed_sensor_amount;
}


function check_config_matches_network(placed_sensor_amount) {
    if (placed_sensor_amount < SENSOR_AMOUNT) {
        throw "Only " + placed_sensor_amount + " of " + SENSOR_AMOUNT + " sensors could be placed";
    }
    for (var i = 0; i < CONFIG.attackers.length; i++) {
        var attacker = CONFIG.attackers[i];
        if (ATTACK_MODE_BY_TYPE[attacker.type] === undefined) {
            throw "Unknown attack type: " + attacker.type;
        }
        if (attacker.node === CENTRAL_SERVER_ID || sim.getMoteWithID(attacker.node) == null) {
            throw "Attacker " + attacker.node + " is not a base station or a sensor";
        }
    }
}

//GENERATE_MSG counts from now, and the script starts a fraction of a second after time 0
function ms_until(seconds_since_start) {
    return Math.round(seconds_since_start * 1000 - time / 1000);
}

function schedule_attacks() {
    for (var i = 0; i < CONFIG.attackers.length; i++) {
        mote = sim.getMoteWithID(CONFIG.attackers[i].node);
        GENERATE_MSG(ms_until(CONFIG.attackers[i].attack_start), SIM_EVENT_ATTACK + i);
    }
}

function schedule_end() {
    mote = sim.getMoteWithID(CENTRAL_SERVER_ID);
    GENERATE_MSG(ms_until(CONFIG.duration_seconds), SIM_EVENT_END);
}

function activate_attack(attack_mote, attacker) {
    var attack_mode = ATTACK_MODE_BY_TYPE[attacker.type];
    var attack_modes = [];
    for (var i = 0; i < AttackModeAmount; i++) {
        attack_modes.push(i === attack_mode);
    }
    writeBoolArray(attack_mote, "attack_modes", attack_modes);
    writeBoolArray(attack_mote, "attack_mode_updated", [true]);
    attack_mote.getInterfaces().getInterfaceOfType(MoteAttributes.class).setAttributes(attacker.type + "=true");
    log.log("[SIM] " + time + " node " + attacker.node + " starts " + attacker.type + "\n");
}

function handle_message() {
    var line = String(msg);
    if (line.indexOf(SIM_EVENT_ATTACK) === 0) {
        var attacker_index = parseInt(line.substring(SIM_EVENT_ATTACK.length), 10);
        activate_attack(mote, CONFIG.attackers[attacker_index]);
    } else if (line === SIM_EVENT_END) {
        log.testOK();
    } else if (line.indexOf(PARSE_TAG) === 0) {
        log.log(time + "\t" + id + "\t" + line + "\n");
    }
}

function run_until_end() {
    while (true) {
        YIELD();
        handle_message();
    }
}


//sim.addMote() only queues the mote: Cooja adds the queued motes once it finishes the current event.
//Keep handing over the turn until they are all in the simulation.
var MAX_WAIT_FOR_MOTES_US = 60 * 1000 * 1000;

function wait_for_motes(expected_amount) {
    var deadline = time + MAX_WAIT_FOR_MOTES_US;
    while (sim.getMotesCount() < expected_amount) {
        if (time > deadline) {
            throw "Only " + sim.getMotesCount() + " of " + expected_amount + " motes were added to the simulation";
        }
        YIELD();
        handle_message();
    }
}

function main() {
    var placed_sensor_amount = build_network();
    if (!CONFIG) {
        return;
    }
    wait_for_motes(1 + BASE_STATION_AMOUNT + placed_sensor_amount);
    check_config_matches_network(placed_sensor_amount);
    schedule_attacks();
    schedule_end();
    run_until_end();
}

main()