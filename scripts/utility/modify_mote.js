function writeFloat(mote, name, value) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(4);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);   // motes are little-endian
    bb.putFloat(value);                           // value must be a number
    mem.setMemorySegment(sym.addr, bb.array());
}
function writeBoolArray(mote, name, values) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) {
        log.log("no symbol " + name + "\n");
        return;
    }

    var bytes = java.lang.reflect.Array.newInstance(
        java.lang.Byte.TYPE,
        values.length
    );

    for (var i = 0; i < values.length; i++) {
        bytes[i] = values[i] ? 1 : 0;
    }

    mem.setMemorySegment(sym.addr, bytes);
}
