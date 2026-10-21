var motes = sim.getMotes();
function writeFloat(mem, name, value) {
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(4);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);   // motes are little-endian
    bb.putFloat(value);                           // value must be a number
    mem.setMemorySegment(sym.addr, bb.array());
}
for (var i = 0; i < motes.length; i++) {
    var p = motes[i].getInterfaces().getPosition();
    var mem = motes[i].getMemory();
    var sym = mem.getSymbolMap().get("is_base_station");

    var bytes = mem.getMemorySegment(sym.addr,1);
    if(bytes[0] == 0) {
        continue;
    }
    log.log("x " + p.getXCoordinate() + " y " + p.getYCoordinate() + "\n" );
    writeFloat(mem,"x_cordinates",p.getXCoordinate());
    writeFloat(mem,"y_cordinates",p.getYCoordinate());

}
log.testOK();



