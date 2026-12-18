load("/home/susu/wildfire_detection_simulation/scripts/utility/modify_mote.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/globals.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/add_mote.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/random.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/configureDgrm.js")
/*structure for windows users (everyone except martin) to run the script with wsl
load("scripts/utility/modify_mote.js");
load("scripts/utility/globals.js");
load("scripts/utility/add_mote.js");
load("scripts/utility/random.js");
load("scripts/utility/configureDgrm.js");
*/

var nodes = "25";
var attack = "sink_h";

//Timeout in simulation milliseconds, breaks if not constant number, so no * +, or variable
TIMEOUT(18000000);
var TIMEOUT_MS = 18000000;

// ---- Placement inputs ----

var SENSOR_AMOUNT = 25;

var BASE_STATIONS = [
    { x: 0, y: 400 },
    { x: 400, y: 0 },
    { x: -400, y: 0 }

];

var MIN_DISTANCE = 100;
var MAX_HOPS = 8;
var MIN_BASES = 2;
var ROUTE_MAX_HOPS = 8;

var MIN_NEIGHBOURS = 2;        // radio neighbours every sensor must have
var MIN_ROUTES_PER_BASE = 2;   // routes with different first hops, per base station:with

var PLACEMENT_RESTARTS = 100;
var PLACEMENT_ATTEMPTS = 2000;

var COVERAGE_RADIUS = TX_DISTANCE / 2.0;
var CENTER_CORD = { x: 0, y: 0, type: 0, mote: null };

// ---- Malicious node configuration ----

//If malicious, then the chance that each occurs 
var SINKHOLE_CHANCE = 0.10;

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
    return Math.sqrt(
        Math.pow(mote1.x - mote2.x, 2) +
        Math.pow(mote1.y - mote2.y, 2)
    );
}

function is_sinkhole_active(rng, malicious_chance) {
    return gen_random(rng) < malicious_chance;
}

function is_forwarding_active(rng, blackhole_chance, selective_forwarding_chance) {
    var ran_num = gen_random(rng);

    if (ran_num < blackhole_chance)
        return FORWARDING_BLACKHOLE_INDEX;

    if (ran_num < blackhole_chance + selective_forwarding_chance)
        return FORWARDING_SELECTIVE_INDEX;

    return FORWARDING_NONE_INDEX;
}

function gen_malicious_actives(rng) {
    return {
        sinkhole: is_sinkhole_active(rng, SINKHOLE_CHANCE),
        forwarding: is_forwarding_active(
            rng,
            BLACKHOLE_CHANCE,
            SELECTIVE_FORWARDING_CHANCE
        )
    };
}

// ---- Network graph ----

// Build an undirected radio graph.
// Base stations are terminal nodes and cannot forward packets.

function build_network(sensors, bases) {
    var nodes = sensors.concat(bases);
    var sensor_count = sensors.length;

    var links = nodes.map(function() {
        return [];
    });

    var is_base = nodes.map(function(p, i) {
        return i >= sensor_count;
    });

    for (var i = 0; i < nodes.length; i++) {
        for (var j = i + 1; j < nodes.length; j++) {
            if (get_mote_distance(nodes[i], nodes[j]) < TX_DISTANCE) {
                links[i].push(j);
                links[j].push(i);
            }
        }
    }

    return {
        links: links,
        is_base: is_base,
        sensor_count: sensor_count
    };
}

// BFS from a sensor.
// Base stations are terminal nodes and are never expanded.

function find_base_hops(start, network) {
    var distance = {};
    var queue = [start];

    distance[start] = 0;

    for (var q = 0; q < queue.length; q++) {
        var current = queue[q];

        if (distance[current] >= MAX_HOPS)
            continue;

        var near = network.links[current];

        for (var i = 0; i < near.length; i++) {
            var next = near[i];

            if (distance[next] !== undefined)
                continue;

            distance[next] = distance[current] + 1;

            if (!network.is_base[next])
                queue.push(next);
        }
    }

    return distance;
}

// Count different routes of at most ROUTE_MAX_HOPS links.
// Routes must have different first-hop neighbours.
function count_short_routes(sensor, base, network) {
    var route_count = 0;

    // Each distinct first-hop neighbour represents a separate route.
    var first_hops = network.links[sensor];

    for (var i = 0; i < first_hops.length; i++) {
        var first_hop = first_hops[i];

        // A direct connection to the target base station.
        if (first_hop === base) {
            route_count++;
            continue;
        }

        // Other base stations cannot be used as relay nodes.
        if (network.is_base[first_hop]) {
            continue;
        }

        // BFS from this first-hop neighbour to the target base.
        var queue = [{
            node: first_hop,
            hops: 1
        }];

        var visited = {};
        visited[sensor] = true;
        visited[first_hop] = true;

        var route_found = false;
        var head = 0;

        while (head < queue.length && !route_found) {
            var current = queue[head++];
            var current_node = current.node;
            var current_hops = current.hops;

            if (current_hops >= ROUTE_MAX_HOPS) {
                continue;
            }

            var neighbours = network.links[current_node];

            for (var j = 0; j < neighbours.length; j++) {
                var next = neighbours[j];

                // Reached the target base station.
                if (next === base) {
                    route_found = true;
                    break;
                }

                // Do not use another base station as a relay.
                if (network.is_base[next]) {
                    continue;
                }

                if (!visited[next]) {
                    visited[next] = true;

                    queue.push({
                        node: next,
                        hops: current_hops + 1
                    });
                }
            }
        }

        if (route_found) {
            route_count++;
        }
    }

    return route_count;
}

// ---- Network validation ----
function network_is_valid(sensors, bases) {
    var network = build_network(sensors, bases);

    for (var s = 0; s < sensors.length; s++) {
        if (!get_sensor_status(s, network, sensors.length, bases.length).valid)
            return false;
    }

    return true;
}

// ---- Fixed base stations ----

function copy_base_stations() {
    if (!BASE_STATIONS || BASE_STATIONS.length < MIN_BASES) {
        throw new Error(
            "BASE_STATIONS must contain at least MIN_BASES fixed locations."
        );
    }

    return BASE_STATIONS.map(function(p) {
        if (typeof p.x !== "number" ||
            typeof p.y !== "number") {
            throw new Error(
                "Every BASE_STATIONS entry must contain numeric x and y coordinates."
            );
        }

        return {
            x: p.x,
            y: p.y
        };
    });
}

// ---- Sensor placement ----

// ---- Sensor quality evaluation ----


function get_sensor_status(
    sensor_index,
    network,
    sensor_count,
    base_count
) {
    var degree = network.links[sensor_index].length;
    var hops = find_base_hops(sensor_index, network);
    var redundant_base_count = 0;

    for (var b = 0; b < base_count; b++) {
        var base_index = sensor_count + b;

        if (hops[base_index] === undefined ||
            hops[base_index] > MAX_HOPS)
            continue;

        if (count_short_routes(sensor_index, base_index, network) >= MIN_ROUTES_PER_BASE)
            redundant_base_count++;
    }

    return {
        valid: degree >= MIN_NEIGHBOURS && redundant_base_count >= MIN_BASES,
        degree: degree,
        redundant_bases: redundant_base_count,

        deficit:
            Math.max(0, MIN_NEIGHBOURS - degree) +
            Math.max(0, MIN_BASES - redundant_base_count)
    };
}
// ---- Remove invalid sensors ----

// Repeatedly remove the least viable sensor until every remaining
// sensor satisfies all network requirements.

function prune_invalid_sensors(sensors, bases) {
    var result = sensors.slice();

    while (result.length > 0) {
        var network = build_network(result, bases);

        var worst_index = -1;
        var worst_deficit = -1;
        var worst_redundant_bases = Infinity;
        var worst_degree = Infinity;

        for (var i = 0; i < result.length; i++) {
            var status = get_sensor_status(
                i,
                network,
                result.length,
                bases.length
            );

            if (status.valid)
                continue;

            if (
                status.deficit > worst_deficit ||
                (
                    status.deficit === worst_deficit &&
                    status.redundant_bases < worst_redundant_bases
                ) ||
                (
                    status.deficit === worst_deficit &&
                    status.redundant_bases === worst_redundant_bases &&
                    status.degree < worst_degree
                )
            ) {
                worst_index = i;
                worst_deficit = status.deficit;
                worst_redundant_bases = status.redundant_bases;
                worst_degree = status.degree;
            }
        }

        // All remaining sensors are valid.

        if (worst_index === -1)
            return result;

        result.splice(worst_index, 1);
    }

    return result;
}
// ---- Replacement for try_sensor_layout() and plan_network() ----
// Keeps build_network, find_base_hops, count_short_routes, network_is_valid,
// get_sensor_status, prune_invalid_sensors and covered_area exactly as they are.

// Hexagonal grid of possible sensor spots around the base stations
function lattice_spots(bases, spacing, shift_x, shift_y, amount) {
    var cx = 0, cy = 0;
    bases.forEach(function(b) { cx += b.x / bases.length; cy += b.y / bases.length; });

    var extent = 0;
    bases.forEach(function(b) { extent = Math.max(extent, get_mote_distance(b, { x: cx, y: cy })); });
    extent += TX_DISTANCE;

    var row_height = spacing * Math.sqrt(3) / 2;
    var rows = Math.ceil(extent / row_height) + 1;
    var cols = Math.ceil(extent / spacing) + 1;
    var spots = [];

    for (var r = -rows; r <= rows; r++) {
        for (var c = -cols; c <= cols; c++) {
            var p = {
                x: cx + (c + shift_x + (Math.abs(r) % 2) / 2) * spacing,
                y: cy + (r + shift_y) * row_height
            };
            p.off = get_mote_distance(p, { x: cx, y: cy });
            if (p.off > extent) continue;
            var near_base = bases.some(function(b) { return get_mote_distance(p, b) < MIN_DISTANCE; });
            if (!near_base) spots.push(p);
        }
    }
    spots.sort(function(a, b) { return a.off - b.off; });
    return spots.slice(0, 3 * amount + 6).map(function(p) { return { x: p.x, y: p.y }; });
}

// Sample cells covered by one sensor, used to see how much area a sensor adds
function coverage_cells(p) {
    var step = COVERAGE_RADIUS / 6, reach = Math.ceil(COVERAGE_RADIUS / step), cells = [];
    var cx = Math.round(p.x / step), cy = Math.round(p.y / step);
    for (var i = cx - reach; i <= cx + reach; i++) {
        for (var j = cy - reach; j <= cy + reach; j++) {
            if (get_mote_distance({ x: i * step, y: j * step }, p) <= COVERAGE_RADIUS) cells.push(i + "," + j);
        }
    }
    return cells;
}

var SMALLEST_VALID = Infinity;

// Start from every spot, keep only valid sensors, then remove sensors one at a time.
// Each time the sensor is removed whose area is mostly covered by others, as long as
// every remaining sensor still satisfies all rules.
function reduce_to_amount(spots, bases) {
    var sensors = prune_invalid_sensors(spots, bases);
    var cells = sensors.map(coverage_cells);
    var count = {};
    cells.forEach(function(list) { list.forEach(function(k) { count[k] = (count[k] || 0) + 1; }); });

    while (sensors.length > SENSOR_AMOUNT) {
        // Try the sensors that add the least area first, stop at the first one that can go
        var losses = sensors.map(function(p, i) {
            var loss = 0;
            for (var k = 0; k < cells[i].length; k++) if (count[cells[i][k]] === 1) loss++;
            return { index: i, loss: loss };
        });
        losses.sort(function(a, b) { return a.loss - b.loss; });

        var best = -1;
        for (var t = 0; t < losses.length && best === -1; t++) {
            var rest = sensors.slice();
            rest.splice(losses[t].index, 1);
            if (network_is_valid(rest, bases)) best = losses[t].index;
        }
        if (best === -1) {
            // No sensor can go without breaking a rule: this is the fewest sensors for this layout
            SMALLEST_VALID = Math.min(SMALLEST_VALID, sensors.length);
            return null;
        }
        cells[best].forEach(function(k) { count[k]--; });
        sensors.splice(best, 1);
        cells.splice(best, 1);
    }
    return sensors;
}

function plan_network(rng) {
    var bases = copy_base_stations();
    if (MIN_DISTANCE >= TX_DISTANCE) throw new Error("MIN_DISTANCE must be smaller than TX_DISTANCE.");

    var best = [], best_area = -1;
    [0.98, 0.9, 0.8, 0.7, 0.6, 0.5, 0.4, 0.34].forEach(function(factor) {
        var spacing = TX_DISTANCE * factor;
        spacing = Math.max(spacing, MIN_DISTANCE * 1.02);
        if (spacing > TX_DISTANCE * 0.98) return;
        [[0, 0], [0.5, 0], [0, 0.5], [0.5, 0.5], [0.25, 0.25], [0.75, 0.25]].forEach(function(shift) {
            var spots = lattice_spots(bases, spacing, shift[0], shift[1], SENSOR_AMOUNT);
            var sensors = reduce_to_amount(spots, bases);
            if (sensors === null) return;
            var area = covered_area(sensors);
            if (sensors.length > best.length || (sensors.length === best.length && area > best_area)) {
                best = sensors;
                best_area = area;
            }
        });
    });

    if (best.length === 0 && SMALLEST_VALID < Infinity) {
        throw new Error("SENSOR_AMOUNT is too low for these base stations. The fewest sensors found " +
            "that satisfy the rules is " + SMALLEST_VALID + ".");
    }
    if (best.length === 0) {
        throw new Error("Could not generate even one sensor satisfying the network rules. " +
            "Check BASE_STATIONS, TX_DISTANCE, MIN_DISTANCE, MIN_BASES and MAX_HOPS.");
    }
    if (best.length < SENSOR_AMOUNT) {
        log.log("WARNING: Requested " + SENSOR_AMOUNT + " sensors, but only " + best.length +
            " could be placed while satisfying all network rules.\n");
    }
    return { sensors: best, bases: bases };
}

// ---- Coverage calculation ----

function covered_area(sensors) {
    var step = COVERAGE_RADIUS / 10;
    var seen = {};
    var count = 0;

    var reach = Math.ceil(COVERAGE_RADIUS / step);

    sensors.forEach(function(s) {
        var cx = Math.round(s.x / step);
        var cy = Math.round(s.y / step);

        for (var i = cx - reach; i <= cx + reach; i++) {
            for (var j = cy - reach; j <= cy + reach; j++) {
                var key = i + "," + j;

                if (
                    !seen[key] &&
                    get_mote_distance(
                        { x: i * step, y: j * step },
                        s
                    ) <= COVERAGE_RADIUS
                ) {
                    seen[key] = true;
                    count++;
                }
            }
        }
    });

    return count * step * step;
}

// ---- Main ----

function main() {
    log.log("Random seed: " + RANDOM_SEED.toString() + "\n");

    var mote_types = load_base_motes();
    var placed_motes = [];

    var rng = construct_rng(RANDOM_SEED);
    var plan = plan_network(rng);

    // Central server is reached over cellular.

    var far_left = plan.sensors.reduce(
        function(m, p) {
            return Math.min(m, p.x);
        },
        CENTER_CORD.x
    );

    var central_cord = {
        x: far_left - 5 * TX_DISTANCE,
        y: CENTER_CORD.y,
        type: 0
    };

    placed_motes.push(
        add_mote_simulation(mote_types.central, central_cord)
    );

    // Remove dummy mote.

    sim.removeMote(sim.getMotes()[0]);

    // Add fixed base stations.

    plan.bases.forEach(function(cord) {
        cord.type = 1;

        placed_motes.push(
            add_mote_simulation(
                mote_types.base,
                cord,
                gen_malicious_actives(rng)
            )
        );
    });

    // Add generated sensors.

    plan.sensors.forEach(function(cord) {
        cord.type = 2;

        placed_motes.push(
            add_mote_simulation(
                mote_types.sensor,
                cord,
                gen_malicious_actives(rng)
            )
        );
    });

    // Coverage statistics.

    var area = covered_area(plan.sensors);

    var best_possible =
        SENSOR_AMOUNT *
        Math.PI *
        COVERAGE_RADIUS *
        COVERAGE_RADIUS;

    log.log(
        "Sensors: " + plan.sensors.length +
        ", base stations: " + plan.bases.length +
        ", covered area: " + Math.round(area) +
        " m2 (" +
        Math.round(100 * area / best_possible) +
        "% of no overlap)\n"
    );

    configureDGRM(placed_motes);

    finalize_registry();

    /* structure for windows users (everyone except martin) to run the script with wsl
    */
   
   var LOG_DIR = "/home/susu/wildfire_detection_simulation/headless_logs/baseline_w_atkcs/" + attack + "/" + nodes + "/";
    log.log("Finalized registry\n");

    /*
    let log_file = new File(
        "headless_logs/cooja-" +
        RANDOM_SEED.toString() +
        ".log"
    );
    */
   let log_file = new File(LOG_DIR + "cooja-"+ RANDOM_SEED.toString() + ".log");

    let log_writer = new FileWriter(log_file, false);

    /*4
    let info_log_file = new File(
        "headless_logs/cooja-info-" +
        RANDOM_SEED.toString() +
        ".log"
    );
    */
   let info_log_file = new File(LOG_DIR + "cooja-"+ RANDOM_SEED.toString() + ".log");

    let info_log_writer = new FileWriter(info_log_file, false);

    info_log_writer.write(`timeout_ms: ${TIMEOUT_MS}\n`);
    info_log_writer.flush();

    info_log_writer.write(`total_placed: ${total_motes}\n`);
    info_log_writer.flush();

    info_log_writer.write(`base_amount: ${plan.bases.length}\n`);
    info_log_writer.flush();

    info_log_writer.write(`requested_sensor_amount: ${SENSOR_AMOUNT}\n`);
    info_log_writer.flush();

    info_log_writer.write(`placed_sensor_amount: ${plan.sensors.length}\n`);
    info_log_writer.flush();

    info_log_writer.write(`min_distance: ${MIN_DISTANCE}\n`);
    info_log_writer.flush();

    info_log_writer.write(`sinkhole_chance: ${SINKHOLE_CHANCE}\n`);
    info_log_writer.flush();

    info_log_writer.write(
        `selective_forwarding_chance: ${SELECTIVE_FORWARDING_CHANCE}\n`
    );
    info_log_writer.flush();

    info_log_writer.write(`blackhole_chance: ${BLACKHOLE_CHANCE}\n`);
    info_log_writer.flush();

    for (let i = 0; i < placed_motes.length; i++) {
        let m = placed_motes[i];

        let out_str =
            `ID: ${i + 1} Type: ${m.type} X:${m.x} Y:${m.y}\n`;

        info_log_writer.write(out_str);
        info_log_writer.flush();
    }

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
}

main();
