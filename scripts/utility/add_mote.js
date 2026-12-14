//Ignore js doc type checking, just a way for us to remember the types
var CENTRAL_TYPE = "central";
var BASE_TYPE = "base";
var SENSOR_TYPE = "sensor";
var total_motes = 0;

var registry_entries = [];
var registry_central_mote = null;
var registry_key_rng = null;

function registry_next_key() {
    if (registry_key_rng == null) {
        registry_key_rng = construct_rng(RANDOM_SEED + 1);
    }
    return Math.floor(gen_range(registry_key_rng, 1, 2147483647)); //random 32bit int rounded
}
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
var MoteAttributes = Java.type("org.contikios.cooja.interfaces.MoteAttributes");
var File = Java.type("java.io.File");
var FileWriter = Java.type("java.io.FileWriter");
var MessageContainer = Java.type("org.contikios.cooja.dialogs.MessageContainer");

/**
 * Base name is base name of file without .c, desc is the name the mote gets in cooja. Right now root, base and sensor are the only valid
*@param {{base_name:string,desc:string}} source
*@return {ContikiMoteType}
*/
function add_mote_type(source) {
    /* structure for windows users (everyone except martin) to run the script with wsl
    var src = new File("/home/susu/wildfire_detection_simulation/wildfire/" + source.base_name + ".c");
    */
    var src = new File("wildfire/" + source.base_name + ".c");

    var type = new ContikiMoteType(gui);

    type.setDescription(source.desc);

    setField(type, "fileSource", src);
    setField(type, "fileFirmware", type.getExpectedFirmwareFile(src.getAbsolutePath()));

    setField(type, "compileCommands",
        "$(MAKE) -j$(CPUS) " + source.base_name + ".cooja TARGET=cooja");

    type.getMoteInterfaceClasses().addAll(type.getDefaultMoteInterfaceClasses());

    var out = MessageContainer.createMessageList(false);
    type.compile(type.getCompileCommands(), type.getCompilationEnvironment(),
        src.getParentFile(), null, null, out, true);

    type.loadMoteFirmware(false);

    sim.addMoteType(type);

    return type
}
/*
 *
 *@return {{central:ContikiMoteType, base:ContikiMoteType, sensor:ContikiMoteType}} - Out object is different is the different mote types 
 */
function load_base_motes() {
    var sources = [{ base_name: "central_server", desc: "root" },
    { base_name: "base_station", desc: "base" },
    { base_name: "sensor_node", desc: "sensor" }
    ];
    var out_object = {};
    out_object["central"] = add_mote_type(sources[0])
    out_object["base"] = add_mote_type(sources[1])
    out_object["sensor"] = add_mote_type(sources[2])

    return out_object
}

var FORWARDING_NONE_INDEX = 0;
var FORWARDING_BLACKHOLE_INDEX = 1;
var FORWARDING_SELECTIVE_INDEX = 2;

var AttackModeBlackhole = 0;
var AttackModeSelectiveForwarding = 1;
var AttackModeSinkhole = 2;
var AttackModeVersion = 3;
var AttackModeNormal = 4;
var AttackModeAmount = 5;


/**
 *
 *@param {ContikiMoteType} mote_type - The type of mote to add, gotten from add mote type
 *@param {{x:number,y:number,type:number,mote:null|Mote}} cord - Cordinate to add mote to simulation
 *@param {{sinkhole:bool,forwarding:number}} malicious_active- Structure of which malicious modes to activate 
 */

function add_mote_simulation(mote_type, cord, malicious_active = {}) {
    var mote = mote_type.generateMote(sim);
    var attack_modes = [];
    for (var i = 0; i < AttackModeAmount; i++) {
        attack_modes.push(false);
    }
    mote.getInterfaces().getMoteID().setMoteID(total_motes + 1);

    mote.getInterfaces().getPosition().setCoordinates(cord.x, cord.y, 0);

    var attribute_interface = mote.getInterfaces().getInterfaceOfType(MoteAttributes.class);

    attribute_interface.setAttributes("sinkhole=false");
    attribute_interface.setAttributes("blackhole=false");
    attribute_interface.setAttributes("selective_forwarding=false");


    if (malicious_active.sinkhole) {
        attack_modes[AttackModeSinkhole] = true;
        attribute_interface.setAttributes("sinkhole=true");
    }
    if (malicious_active.forwarding === FORWARDING_BLACKHOLE_INDEX) {
        attack_modes[AttackModeBlackhole] = true;
        attribute_interface.setAttributes("blackhole=true");
    }
    if (malicious_active.forwarding === FORWARDING_SELECTIVE_INDEX) {
        attack_modes[AttackModeSelectiveForwarding] = true;
        attribute_interface.setAttributes("selective_forwarding=true");
    }
    writeBoolArray(mote, "attack_modes", attack_modes);
    writeBoolArray(mote, "attack_mode_updated", [true]);

    // Set the mote id and key and add it to the registry
    var node_id = total_motes + 1;
    var key = registry_next_key();
    attribute_interface.setAttributes("node_key=" + key);
    writeUint32(mote, "node_key", key);

    // determine the type of mote and add it to the registry
    var desc = mote_type.getDescription();
    var type_num = desc === "base" ? 1 : (desc === "sensor" ? 2 : 0);

    registry_entries.push({ id: node_id, key: key, type: type_num });
    if (type_num === 0) {
        registry_central_mote = mote;
    }

    total_motes += 1;
    sim.addMote(mote);
    cord.mote = mote;
    return cord;
}


// Builds the central's identity table from every mote (id, key, type)
//Must run AFTER all motes are placed ( central is added first).

function finalize_registry() {
    if (registry_central_mote == null) {
        log.log("finalize_registry: no central mote\n");
        return;
    }

    // Build the identity table
    var ids = [], keys = [], types = [];
    for (var i = 0; i < registry_entries.length; i++) {
        ids.push(registry_entries[i].id);
        keys.push(registry_entries[i].key);
        types.push(registry_entries[i].type);
    }

    // Write the identity table to the central mote
    var attrs = registry_central_mote.getInterfaces().getInterfaceOfType(MoteAttributes.class);
    attrs.setAttributes("reg_ids=" + ids.join("/"));
    attrs.setAttributes("reg_keys=" + keys.join("/"));
    attrs.setAttributes("reg_types=" + types.join("/"));
    attrs.setAttributes("reg_count=" + ids.length);

    writeUint16Array(registry_central_mote, "reg_ids", ids);
    writeUint32Array(registry_central_mote, "reg_keys", keys);
    writeUint8Array(registry_central_mote, "reg_types", types);
    writeUint16(registry_central_mote, "reg_count", ids.length);
}

