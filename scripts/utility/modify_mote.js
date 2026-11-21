function writeFloat(mote, name, value) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(4);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);   // motes are little-endian
    bb.putFloat(value);                           // value must be a number
    mem.setMemorySegment(sym.addr, bb.array());
}
function writeUint16(mote, name, value) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(2);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);
    bb.putShort((value & 0xffff));
    mem.setMemorySegment(sym.addr, bb.array());
}
function writeUint32(mote, name, value) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(4);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);
    bb.putInt(value | 0);
    mem.setMemorySegment(sym.addr, bb.array());
}
function writeUint16Array(mote, name, values) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(values.length * 2);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);
    for (var i = 0; i < values.length; i++) {
        bb.putShort((values[i] & 0xffff));
    }
    mem.setMemorySegment(sym.addr, bb.array());
}
function writeUint32Array(mote, name, values) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bb = java.nio.ByteBuffer.allocate(values.length * 4);
    bb.order(java.nio.ByteOrder.LITTLE_ENDIAN);
    for (var i = 0; i < values.length; i++) {
        bb.putInt(values[i] | 0);
    }
    mem.setMemorySegment(sym.addr, bb.array());
}
function writeUint8Array(mote, name, values) {
    var mem = mote.getMemory();
    var sym = mem.getSymbolMap().get(name);
    if (sym == null) { log.log("no symbol " + name + "\n"); return; }

    var bytes = java.lang.reflect.Array.newInstance(java.lang.Byte.TYPE, values.length);
    for (var i = 0; i < values.length; i++) {
        bytes[i] = (values[i] & 0xff);
    }
    mem.setMemorySegment(sym.addr, bytes);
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
