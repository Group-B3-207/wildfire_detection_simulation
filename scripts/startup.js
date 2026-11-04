var base_station_amount = 10;
var sensor_amount = 30;

var total_motes = 0;
var tx_range = 50;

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

function add_mote_simulation(mote_type, center) {
    var mote = mote_type.generateMote(sim);
    mote.getInterfaces().getMoteID().setMoteID(total_motes + 1);
    var angle = Math.random() * Math.PI * 2;
    var radius = Math.random() * tx_range;

    var x = Math.floor(center.x + radius * Math.cos(angle));
    var y = Math.floor(center.y + radius * Math.sin(angle));

    mote.getInterfaces().getPosition().setCoordinates(x, y, 0);
    total_motes += 1;
    sim.addMote(mote);
    return { x: x, y: y };
}

function add_mote_simulation_sensor(mote_type, center, central_cord) {
    var mote = mote_type.generateMote(sim);
    mote.getInterfaces().getMoteID().setMoteID(total_motes + 1);

    var x;
    var y;
    var distance;

    do {
        var angle = Math.random() * Math.PI * 2;
        var radius = Math.random() * tx_range;

        x = Math.floor(center.x + radius * Math.cos(angle));
        y = Math.floor(center.y + radius * Math.sin(angle));
        var dx = central_cord.x - x;
        var dy = central_cord.y - y;
        distance = Math.sqrt(dx * dx + dy * dy);
    } while (distance <= tx_range);


    mote.getInterfaces().getPosition().setCoordinates(x, y, 0);
    total_motes += 1;
    sim.addMote(mote);
    return { x: x, y: y };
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

    cords.push(add_mote_simulation(central_server, { x: 0, y: 0 }));

    for (var i = 0; i < base_station_amount; i++) {
        var index = Math.floor(Math.random() * cords.length);
        cords.push(add_mote_simulation(base_station, cords[index]));
    }

    for (var i = 0; i < sensor_amount; i++) {
        var index = Math.floor((Math.random() * (cords.length - 1)) + 1);
        cords.push(add_mote_simulation_sensor(sensor_node, cords[index], cords[0]));
    }

}
try {
    startup();
} catch (e) {
    log.log("startup failed: " + e + "\n");
    if (e.javaException) e.javaException.printStackTrace();
}
