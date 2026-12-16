load("scripts/utility/modify_mote.js");
load("scripts/utility/globals.js");
load("scripts/utility/add_mote.js");
load("scripts/utility/random.js");
load("scripts/utility/configureDgrm.js");
/*structure for windows users (everyone except martin) to run the script with wsl
load("/home/susu/wildfire_detection_simulation/scripts/utility/modify_mote.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/globals.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/add_mote.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/random.js");
load("/home/susu/wildfire_detection_simulation/scripts/utility/configureDgrm.js")
*/

//Timeout in simulation milliseconds, breaks if not constant number, so no * +, or variable
TIMEOUT(3600000);
var TIMEOUT_MS = 3600000;

// ---- Placement inputs ----

var SENSOR_AMOUNT = 40;

var BASE_STATIONS = [
    { x: 0, y: -500 },
    { x: 500, y: 0 },
    { x: 0, y: 500 },
    { x: -500, y: 0 }
];

var MIN_DISTANCE = 100;
var MAX_HOPS = 4;
var MIN_BASES = 2;
var ROUTE_MAX_HOPS = 4;

var PLACEMENT_RESTARTS = 100;
var PLACEMENT_ATTEMPTS = 2000;

var COVERAGE_RADIUS = TX_DISTANCE / 2.0;
var CENTER_CORD = { x: 0, y: 0, type: 0, mote: null };

// ---- Malicious node configuration ----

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
    var base_count = bases.length;

    for (var s = 0; s < sensors.length; s++) {

        // At least two other nodes within radio range.

        if (network.links[s].length < 2)
            return false;

        // At least MIN_BASES different base stations reachable.

        var hops = find_base_hops(s, network);
        var redundant_base_count = 0;

        for (var b = 0; b < base_count; b++) {
            var base_index = sensors.length + b;

            if (hops[base_index] === undefined ||
                hops[base_index] > MAX_HOPS)
                continue;

            // Every qualifying base must have two different routes.

            if (count_short_routes(s, base_index, network) >= 2)
                redundant_base_count++;
        }

        if (redundant_base_count < MIN_BASES)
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

// Generate sensors around fixed base stations and existing sensors.
// If no further sensor can be placed, return the partial layout.

function try_sensor_layout(rng, bases) {
    var sensors = [];
    var placed = bases.slice();

    for (var s = 0; s < SENSOR_AMOUNT; s++) {
        var accepted = false;

        for (var attempt = 0;
            attempt < PLACEMENT_ATTEMPTS;
            attempt++) {

            var anchor = placed[
                Math.floor(gen_random(rng) * placed.length)
            ];

            var angle = gen_random(rng) * Math.PI * 2;

            var radius = MIN_DISTANCE +
                gen_random(rng) *
                Math.max(0, TX_DISTANCE * 0.98 - MIN_DISTANCE);

            if (radius >= TX_DISTANCE)
                continue;

            var candidate = {
                x: anchor.x + Math.cos(angle) * radius,
                y: anchor.y + Math.sin(angle) * radius
            };

            // Minimum separation from all existing nodes.

            var separated = true;

            for (var n = 0; n < placed.length; n++) {
                if (get_mote_distance(candidate, placed[n]) < MIN_DISTANCE) {
                    separated = false;
                    break;
                }
            }

            if (!separated)
                continue;

            sensors.push(candidate);
            placed.push(candidate);

            accepted = true;
            break;
        }

        // Return partial layout instead of throwing an error.

        if (!accepted)
            break;
    }

    return sensors;
}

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

        if (count_short_routes(sensor_index, base_index, network) >= 2)
            redundant_base_count++;
    }

    return {
        valid: degree >= 2 && redundant_base_count >= MIN_BASES,
        degree: degree,
        redundant_bases: redundant_base_count,

        deficit:
            Math.max(0, 2 - degree) +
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

// ---- Network planning ----

function plan_network(rng) {
    var bases = copy_base_stations();

    if (MIN_DISTANCE >= TX_DISTANCE) {
        throw new Error(
            "MIN_DISTANCE must be smaller than TX_DISTANCE."
        );
    }

    if (MAX_HOPS < 1 || ROUTE_MAX_HOPS < 1) {
        throw new Error(
            "MAX_HOPS and ROUTE_MAX_HOPS must be at least 1."
        );
    }

    var best_sensors = [];

    for (var restart = 0;
        restart < PLACEMENT_RESTARTS;
        restart++) {

        // Generate a candidate layout, possibly incomplete.

        var candidate_sensors = try_sensor_layout(rng, bases);

        // Remove sensors that violate network requirements.

        var valid_sensors = prune_invalid_sensors(
            candidate_sensors,
            bases
        );

        // Keep the largest valid layout found so far.

        if (valid_sensors.length > best_sensors.length) {
            best_sensors = valid_sensors;
        }

        // Cannot improve beyond requested amount.

        if (best_sensors.length === SENSOR_AMOUNT)
            break;
    }

    // Only fail if no valid sensor network was found.

    if (best_sensors.length === 0) {
        throw new Error(
            "Could not generate even one sensor satisfying the network rules. " +
            "Check BASE_STATIONS, TX_DISTANCE, MIN_DISTANCE, MIN_BASES and MAX_HOPS."
        );
    }

    // Report if fewer sensors were placed than requested.

    if (best_sensors.length < SENSOR_AMOUNT) {
        log.log(
            "WARNING: Requested " + SENSOR_AMOUNT +
            " sensors, but only " + best_sensors.length +
            " could be placed while satisfying all network rules.\n"
        );

        log.log(
            "Using the largest valid layout found across " +
            PLACEMENT_RESTARTS + " attempts.\n"
        );
    }

    return {
        sensors: best_sensors,
        bases: bases
    };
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
    var LOG_DIR = "/home/susu/wildfire_detection_simulation/headless_logs/cooja-";
    */
    log.log("Finalized registry\n");

    /*
    let log_file = new File(LOG_DIR + RANDOM_SEED.toString() + ".log");
    */
    let log_file = new File(
        "headless_logs/cooja-" +
        RANDOM_SEED.toString() +
        ".log"
    );

    let log_writer = new FileWriter(log_file, false);

    /*
    let info_log_file = new File(LOG_DIR + RANDOM_SEED.toString() + ".log");
    */
    let info_log_file = new File(
        "headless_logs/cooja-info-" +
        RANDOM_SEED.toString() +
        ".log"
    );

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

