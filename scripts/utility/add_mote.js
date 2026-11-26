//Ignore js doc type checking, just a way for us to remember the types
var CENTRAL_TYPE = "central";
var BASE_TYPE = "base";
var SENSOR_TYPE = "sensor";
var total_motes = 0;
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
var MessageContainer = Java.type("org.contikios.cooja.dialogs.MessageContainer");

var PROJECT_DIR = "/home/susu/wildfire_detection_simulation/wildfire/";
/**
 * Base name is base name of file without .c, desc is the name the mote gets in cooja. Right now root, base and sensor are the only valid
*@param {{base_name:string,desc:string}} source
*@return {ContikiMoteType}
*/
function add_mote_type(source) {
    var src = new File(PROJECT_DIR + source.base_name + ".c");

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
 *@param {{x:number,y:number}} cord - Cordinate to add mote to simulation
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
    total_motes += 1;
    sim.addMote(mote);
    return cord;
}

