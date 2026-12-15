//Trying some ai bs, backup if not work
load("scripts/utility/modify_mote.js");
load("scripts/utility/globals.js");
load("scripts/utility/add_mote.js");
load("scripts/utility/random.js");
load("scripts/utility/configureDgrm.js");
//Timeout in simulation milliseconds, breaks if not constant number, so no * +, or variable
TIMEOUT(3600000);
var TIMEOUT_MS = 3600000;
var BASE_STATION_AMOUNT = 9;
var SENSOR_AMOUNT = 40;

var DISTANCE_BETWEEN_BASE = TX_DISTANCE - 5
var MIN_DISTANCE = 10;

var MAX_PR_ROW = 3;

var CENTER_CORD = { x: 0, y: 0, type: 0, mote: null };

var RANDOM_OFFSET_X = TX_DISTANCE - 10;
var RANDOM_OFFSET_Y = TX_DISTANCE - 10;

var MAX_ATTEMPTS = 100;

//If malicious, then the chance that each occurs 
var SINKHOLE_CHANCE = 0.0;

//Cannot be both. Tested via generaing number between 0 and 1. 
//If num < blackhole, then blackhole 
//If blackhole < num < blackhole + selective, then selective 
//If blackhole + selective < num, then none 
//I.e. Selective is 0.3, blackhole is 0.2, num is 0.4, then selective as 0.2 < 0.4 < (0.2 + 0.3)
//Blackhole is returned first, so lets say blackhole 1.0, selective 1.0, then always blackhole
var SELECTIVE_FORWARDING_CHANCE = 0.0;
var BLACKHOLE_CHANCE = 0.0;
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

var AREA = { x: 0, y: 0, width: 300, height: 200 };
var NODE_AMOUNT = 60;
var MAX_HOPS = 4;                          // node -> base station
var MIN_BASES = 2;                         // different base stations within MAX_HOPS
var SPACING_FACTOR = 0.9;                  // max node spacing as a share of TX_DISTANCE
var COVERAGE_RADIUS = TX_DISTANCE / 2.0;   // area one node is considered to cover

function dist(a, b) {
    var dx = a.x - b.x, dy = a.y - b.y;
    return Math.sqrt(dx * dx + dy * dy);
}

// Jittered hexagonal layout with `count` points, or null if they do not fit.
function make_layout(rng, count) {
    var spacing = Math.sqrt(2 * AREA.width * AREA.height / (Math.sqrt(3) * count));
    spacing = Math.max(MIN_DISTANCE, Math.min(spacing, TX_DISTANCE * SPACING_FACTOR));
    var cx = AREA.x + AREA.width / 2, cy = AREA.y + AREA.height / 2;

    while (true) {
        var points = [];
        var margin = spacing / 4, row_height = spacing * Math.sqrt(3) / 2;
        for (var row = 0, y = AREA.y + margin; y <= AREA.y + AREA.height - margin; row++, y += row_height) {
            for (var x = AREA.x + margin + (row % 2) * spacing / 2; x <= AREA.x + AREA.width - margin; x += spacing) {
                points.push({ x: x, y: y });
            }
        }
        if (points.length >= count) break;
        if (spacing <= MIN_DISTANCE) return null;
        spacing = Math.max(MIN_DISTANCE, spacing * 0.98);
    }

    // If there are too few nodes to fill the area, keep one connected block in the middle
    function centrality(p) {
        return Math.max(Math.abs(p.x - cx) / AREA.width, Math.abs(p.y - cy) / AREA.height);
    }
    points.sort(function(a, b) { return centrality(a) - centrality(b); });
    points = points.slice(0, count);

    // Jitter small enough to keep MIN_DISTANCE and the links between neighbours
    var jitter = Math.max(0, Math.min(spacing - MIN_DISTANCE, TX_DISTANCE - spacing, 0.3 * spacing)) / (2 * Math.SQRT2);
    if (jitter > 0) {
        points = points.map(function(p) {
            return generate_random_mote_cordinate(rng, p.x - jitter, p.y - jitter, p.x + jitter, p.y + jitter);
        });
    }
    return points;
}

function neighbour_lists(points) {
    return points.map(function(a, i) {
        var list = [];
        for (var j = 0; j < points.length; j++) {
            if (i !== j && dist(a, points[j]) <= TX_DISTANCE) list.push(j);
        }
        return list;
    });
}

// Breadth-first search from one node. Base stations end a route, they do not forward.
// `failed` is a node that is switched off (-1 for none).
function search(start, links, is_base, failed) {
    var parent = {}, found = [], frontier = [start];
    parent[start] = -1;
    for (var hop = 0; hop < MAX_HOPS && frontier.length > 0; hop++) {
        var next = [];
        for (var i = 0; i < frontier.length; i++) {
            var near = links[frontier[i]];
            for (var k = 0; k < near.length; k++) {
                var n = near[k];
                if (n === failed || parent[n] !== undefined) continue;
                parent[n] = frontier[i];
                if (is_base[n]) found.push(n); else next.push(n);
            }
        }
        frontier = next;
    }
    return { bases: found, parent: parent };
}

// Number of broken rules for one node (0 = node is fine)
function node_penalty(node, links, is_base) {
    var result = search(node, links, is_base, -1);
    var penalty = Math.max(0, MIN_BASES - result.bases.length);
    if (result.bases.length === 0) return penalty + 1;
    // Backup routes: switching off any single relay must still leave a route.
    // Only relays on the shortest route can break it, so only those are tested.
    for (var r = result.parent[result.bases[0]]; r !== node; r = result.parent[r]) {
        if (search(node, links, is_base, r).bases.length === 0) return penalty + 1;
    }
    return penalty;
}

function total_penalty(links, is_base) {
    var sum = 0;
    for (var i = 0; i < links.length; i++) {
        if (!is_base[i]) sum += node_penalty(i, links, is_base);
    }
    return sum;
}

// Pick which `amount` points become base stations: greedy, then improve by swapping.
function choose_bases(links, amount) {
    var is_base = [], chosen = [];
    function best_candidate() {
        var best = -1, best_score = Infinity;
        for (var c = 0; c < links.length; c++) {
            if (is_base[c]) continue;
            is_base[c] = true;
            var score = total_penalty(links, is_base);
            is_base[c] = false;
            if (score < best_score) { best = c; best_score = score; }
        }
        return { index: best, score: best_score };
    }
    var score = Infinity;
    while (chosen.length < amount) {
        var add = best_candidate();
        is_base[add.index] = true;
        chosen.push(add.index);
        score = add.score;
    }
    for (var pass = 0; pass < 3 && score > 0; pass++) {
        for (var b = 0; b < chosen.length && score > 0; b++) {
            var old = chosen[b];
            is_base[old] = false;
            var swap = best_candidate();
            if (swap.score < score) { chosen[b] = swap.index; score = swap.score; }
            is_base[chosen[b]] = true;
        }
    }
    return { is_base: is_base, penalty: score };
}

// Fewest base stations (found by heuristic) for which every rule holds
function plan_network(rng) {
    for (var nodes = NODE_AMOUNT; nodes > 0; nodes--) {
        for (var amount = MIN_BASES; amount <= nodes + MIN_BASES; amount++) {
            var points = make_layout(rng, nodes + amount);
            if (points === null) break;   // area is full: try one node less
            var choice = choose_bases(neighbour_lists(points), amount);
            if (choice.penalty === 0) {
                return {
                    bases: points.filter(function(p, i) { return choice.is_base[i]; }),
                    sensors: points.filter(function(p, i) { return !choice.is_base[i]; })
                };
            }
        }
    }
    throw new Error("No layout satisfies the rules. Check AREA, TX_DISTANCE and MIN_DISTANCE.");
}

function area_coverage(sensors) {
    var steps = 100, covered = 0;
    for (var i = 0; i < steps; i++) {
        for (var j = 0; j < steps; j++) {
            var p = { x: AREA.x + (i + 0.5) * AREA.width / steps, y: AREA.y + (j + 0.5) * AREA.height / steps };
            if (sensors.some(function(s) { return dist(p, s) <= COVERAGE_RADIUS; })) covered++;
        }
    }
    return covered / (steps * steps);
}
function old() {
    log.log("Random seed: " + RANDOM_SEED.toString() + "\n");
    var mote_types = load_base_motes();
    var placed_motes = [];

    var rng = construct_rng(RANDOM_SEED);

    var out_mote = add_mote_simulation(mote_types.central, CENTER_CORD)
    placed_motes.push(out_mote)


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
            var out_mote = add_mote_simulation(mote_types.base, mote_cord, gen_malicious_actives(rng));
            placed_motes.push(out_mote);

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
                var out_mote = add_mote_simulation(mote_types.sensor, random_cord, gen_malicious_actives(rng));
                placed_motes.push(out_mote);
                placed_sensor_amount += 1;
                break;
            }
            attempts += 1;
        }
    }
}


function main() {
    // ---- Settings (TX_DISTANCE, MIN_DISTANCE, RANDOM_SEED, CENTER_CORD come from your script) ----
    // ---- Build the simulation ----
    var mote_types = load_base_motes();
    var placed_motes = [];
    var rng = construct_rng(RANDOM_SEED);

    // The central server is reached over cellular, so its position does not matter.
    // It is kept well outside the area so no node can reach it by radio.
    var central_cord = { x: AREA.x - 10 * TX_DISTANCE, y: AREA.y - 10 * TX_DISTANCE, type: 0 };
    placed_motes.push(add_mote_simulation(mote_types.central, central_cord));

    //Remove dummy mote
    sim.removeMote(sim.getMotes()[0]);

    var plan = plan_network(rng);

    plan.bases.forEach(function(cord) {
        cord.type = 1;
        placed_motes.push(add_mote_simulation(mote_types.base, cord, gen_malicious_actives(rng)));
    });
    plan.sensors.forEach(function(cord) {
        cord.type = 2;
        placed_motes.push(add_mote_simulation(mote_types.sensor, cord, gen_malicious_actives(rng)));
    });

    log.log("Nodes: " + plan.sensors.length + "/" + NODE_AMOUNT +
        ", base stations: " + plan.bases.length +
        ", coverage: " + Math.round(100 * area_coverage(plan.sensors)) + "%\n");
    configureDGRM(placed_motes)


    finalize_registry();

    log.log("Finalized registry\n");
    let log_file = new File("headless_logs/cooja-" + RANDOM_SEED.toString() + ".log");
    let log_writer = new FileWriter(log_file, false);

    let info_log_file = new File("headless_logs/cooja-info-" + RANDOM_SEED.toString() + ".log");
    let info_log_writer = new FileWriter(info_log_file, false);


    info_log_writer.write(`timeout_ms: ${TIMEOUT_MS}\n`);
    info_log_writer.flush();
    info_log_writer.write(`total_placed: ${total_motes}\n`);
    info_log_writer.flush();
    //info_log_writer.write(`missed_sensors: ${SENSOR_AMOUNT - placed_sensor_amount}\n`);
    //info_log_writer.flush();
    info_log_writer.write(`base_amount: ${plan.bases.length}\n`);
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
