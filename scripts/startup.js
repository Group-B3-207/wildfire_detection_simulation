//Constanst are in all caps
//Compiler is Nashorn, which does not have const, let and macros
//Stupid ass Nashorn has not implemented classes
var BASE_STATION_AMOUNT = 10;
var SENSOR_NODE_AMOUNT = 30;
var MIN_NEIGHBORS = 2;

var CENTRAL_TYPE = "central";
var BASE_TYPE = "base";
var SENSOR_TYPE = "sensor";

var MAX_RETRIES = 5;

var total_motes = 0;
var TX_RANGE = 50;
var MIN_DISTANCE = 30;

var RANDOM_SEED = 67;
//Stupid bitch ass dumb ass Nashorn does not have imul
//Multiply two numbers as they were 32-bit
function imul(a, b) {
    var ah = (a >>> 16) & 0xffff, al = a & 0xffff;
    var bh = (b >>> 16) & 0xffff, bl = b & 0xffff;
    return ((al * bl) + (((ah * bl + al * bh) << 16) >>> 0)) | 0;
}

//###### custom rng class, constuctor and methods
function gen(self) {
    self.seed |= 0;
    self.seed = self.seed + 0x9e3779b9 | 0;
    let t = self.seed ^ self.seed >>> 16;
    t = imul(t, 0x21f0aaad);
    t = t ^ t >>> 15;
    t = imul(t, 0x735a2d97);
    return ((t = t ^ t >>> 15) >>> 0) / 4294967296;
}
function gen_range(self, floor, ceil) {
    return (gen(self) * (ceil - floor)) + floor;
}
function set_seed(self, seed) {
    self.seed = seed;
}
function construct_rng(seed) {
    return { seed: seed, gen: gen, gen_range: gen_range, set_seed: set_seed };
}
//######

function setField(obj, name, val) {
    var c = obj.getClass();
    while (c != null) {
        try {
            var f = c.getDeclaredField(name);
            f.setAccessible(true);
            f.set(obj, val);
            return;
        } catch (e) { c = c.getSuperclass(); }
    }
    throw "No field " + name;
}

var ContikiMoteType = Java.type("org.contikios.cooja.contikimote.ContikiMoteType");
var File = Java.type("java.io.File");
var MessageContainer = Java.type("org.contikios.cooja.dialogs.MessageContainer");

function add_mote_type(source) {
    var src = new File("wildfire/" + source.base_name + ".c");

    var type = new ContikiMoteType(gui);

    type.setDescription(source.desc);
    // If your version has setIdentifier, call it with a unique id; otherwise
    // check whether loadMoteFirmware/configureAndInit assigns one.

    setField(type, "fileSource", src);
    setField(type, "fileFirmware", type.getExpectedFirmwareFile(src.getAbsolutePath()));

    setField(type, "compileCommands",
        "$(MAKE) -j$(CPUS) " + source.base_name + ".cooja TARGET=cooja");
    // Default interfaces (what setBaseConfigXML does when none are given)
    type.getMoteInterfaceClasses().addAll(type.getDefaultMoteInterfaceClasses());

    // Compile synchronously, without any dialog
    var out = MessageContainer.createMessageList(false);
    type.compile(type.getCompileCommands(), type.getCompilationEnvironment(),
        src.getParentFile(), null, null, out, true);

    // Load the compiled library
    type.loadMoteFirmware(false);

    sim.addMoteType(type);

    return type;
}

function get_distance(cord1, cord2) {
    var dx = cord1.x - cord2.x;
    var dy = cord1.y - cord2.y;

    var distance = Math.sqrt(dx * dx + dy * dy);
    return distance;
}

function is_in_min_range(cord, placed_motes, min_range) {
    for (let i = 0; i < placed_motes.length; i++) {
        let mote_cord = placed_motes[i];
        let distance = get_distance(cord, mote_cord.cord);
        if (distance < min_range) {
            return true;
        }
    }
    return false;
}
//Generates random cord, no limitation
function gen_random_cord(center, min_range, rng) {
    var angle = rng.gen_range(rng, 0, Math.PI * 2);
    var radius = rng.gen_range(rng, min_range, TX_RANGE);

    var x = Math.floor(center.x + radius * Math.cos(angle));
    var y = Math.floor(center.y + radius * Math.sin(angle));
    return { x: x, y: y };
}

function select_random_cord(placed_motes, filter, rng) {
    if (placed_motes.length == 0) {
        return { cord: { x: 0, y: 0 } };
    }
    var rest = placed_motes.filter(filter(placed_motes));
    if (rest.length == 0) {
        var index = Math.floor(rng.gen_range(rng, 0, placed_motes.length));
        return placed_motes[index];
    }
    var index = Math.floor(rng.gen_range(rng, 0, rest.length));
    return rest[index];
}
function filter_none(placed_motes) {
    return function(cord) {
        return true;
    }
}

function filter_central(placed_motes) {
    return function(cord) {
        return cord.type !== CENTRAL_TYPE;
    }
}
function filter_prioritize_low_neighbors(placed_motes) {
    return function(cord) {
        var neighbors = get_neighbors(cord, placed_motes);
        return neighbors.length < MIN_NEIGHBORS;
    }
}


function filter_base_many_base(placed_motes) {
    function is_base(node) {
        return node.type === BASE_TYPE;
    }
    return function(cord) {
        var neighbors = get_neighbors(cord, placed_motes);
        var only_base = neighbors.filter(is_base);
        if (cord.type === BASE_TYPE) {
            return only_base.length === 0;
        }
        else {
            return only_base.length < 2;
        }
    }
}
function filter_prioritize_nodes(placed_motes) {
    return function(cord) {
        cord.type === SENSOR_TYPE;
    }
}

function filter_prioritize_low_neighbors_and_central(placed_motes) {
    return function(cord) {
        var neighbors = get_neighbors(cord, placed_motes);
        return neighbors.length < MIN_NEIGHBORS && cord.type != CENTRAL_TYPE;
    }
}

var MAX_ATTEMPTS = 50;
//Generates valid cordinate with min range
function gen_valid_cord(placed_motes, min_range, filter, rng) {
    for (var k = 0; k < MAX_ATTEMPTS; k++) {
        var center = select_random_cord(placed_motes, filter, rng);
        var cord = gen_random_cord(center.cord, min_range, rng);
        if (!is_in_min_range(cord, placed_motes, min_range)) {
            return [cord, true];
        }
    }
    return [null, false];
}

function gen_valid_sensor_cord(placed_motes, min_range, filter, rng) {
    for (var k = 0; k < MAX_ATTEMPTS; k++) {
        var center = select_random_cord(placed_motes, filter, rng);
        var cord = gen_random_cord(center.cord, min_range, rng);
        if (!is_in_min_range(cord, placed_motes, min_range) && get_distance(cord, placed_motes[0].cord) > TX_RANGE) {
            return [cord, true];
        }
    }
    return [null, false];
}



function add_mote_simulation(mote_type, cord) {
    var mote = mote_type.generateMote(sim);
    mote.getInterfaces().getMoteID().setMoteID(total_motes + 1);

    mote.getInterfaces().getPosition().setCoordinates(cord.x, cord.y, 0);
    total_motes += 1;
    sim.addMote(mote);
    return cord;
}


function shuffle_array(arr, rng) {
    let current_index = arr.length;

    while (current_index != 0) {
        let random_index = Math.floor(rng.gen_range(rng, 0, current_index));
        current_index -= 1;
        let rand_val = arr[random_index];
        arr[random_index] = arr[current_index];
        arr[current_index] = rand_val;
    }
}

function get_neighbors(node, motes) {
    var neighbors = [];
    for (var i = 0; i < motes.length; i++) {
        if (motes[i] !== node && get_distance(node.cord, motes[i].cord) < TX_RANGE) {
            neighbors.push(motes[i]);
        }
    }
    return neighbors;
}


function startup() {
    log.log("Running startup script\n");

    var sources = [{ base_name: "central_server", desc: "root" },
    { base_name: "base_station", desc: "base" },
    { base_name: "sensor_node", desc: "sensor" }
    ];
    var central_server = add_mote_type(sources[0]);
    var base_station = add_mote_type(sources[1]);
    var sensor_node = add_mote_type(sources[2]);

    var cords = [];
    var rng = construct_rng(RANDOM_SEED);
    var nodes_to_add = [];
    var cord = { x: 0, y: 0 };
    var central = {
        cord: cord,
        type: CENTRAL_TYPE,
    };

    add_mote_simulation(central_server, cord)
    cords.push(central);

    for (var i = 0; i < BASE_STATION_AMOUNT; i++) {
        nodes_to_add.push({ type: BASE_TYPE, retries: 0 });
    }
    for (var i = 0; i < SENSOR_NODE_AMOUNT; i++) {
        nodes_to_add.push({ type: SENSOR_TYPE, retries: 0 });
    }
    var could_not_place = 0;
    shuffle_array(nodes_to_add, rng);
    while (nodes_to_add.length > 0) {
        var type_to_add = nodes_to_add.pop();
        if (type_to_add.type === BASE_TYPE) {
            var out = gen_valid_cord(cords, MIN_DISTANCE, filter_prioritize_nodes, rng);
            var is_valid = out[1];
            if (!is_valid) {
                if (type_to_add.retries < MAX_RETRIES) {
                    nodes_to_add.unshift(type_to_add);
                    type_to_add.retries += 1;
                }
                else {
                    could_not_place += 1;
                }
                continue;
            }
            var base = {
                cord: add_mote_simulation(base_station, out[0]),
                type: BASE_TYPE,
            };
            cords.push(base);
        }

        if (type_to_add.type === SENSOR_TYPE) {
            var out = gen_valid_sensor_cord(cords, MIN_DISTANCE, filter_prioritize_low_neighbors_and_central, rng);
            var is_valid = out[1];
            if (!is_valid) {
                if (type_to_add.retries < MAX_RETRIES) {
                    nodes_to_add.unshift(type_to_add);
                    type_to_add.retries += 1;
                }
                else {
                    could_not_place += 1;
                }
            }
            var sensor = {
                cord: add_mote_simulation(sensor_node, out[0]),
                type: SENSOR_TYPE,
            };
            cords.push(sensor);
        }
    }
    let no_neighbors_amount = 0;
    for (var i = 0; i < cords.length; i++) {
        var node = cords[i];
        if (node.type !== BASE_TYPE) {
            continue;
        }
        var base_station_neighbors = get_neighbors(node, cords);
        if (base_station_neighbors.length >= MIN_NEIGHBORS) {
            continue;
        }
        no_neighbors_amount += 1;
    }

    log.log("Could not place: ");
    log.log(could_not_place);
    log.log("\n");
    log.log("Under min neighbors: ");
    log.log(no_neighbors_amount);
    log.log("\n");
}
try {
    startup();
} catch (e) {
    log.log("startup failed: " + e + "\n");
    if (e.javaException) e.javaException.printStackTrace();
}
