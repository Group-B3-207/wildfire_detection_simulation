//Stupid bitch ass dumb ass Nashorn does not have imul
//Multiply two numbers as they were 32-bit
function imul(a, b) {
    var ah = (a >>> 16) & 0xffff, al = a & 0xffff;
    var bh = (b >>> 16) & 0xffff, bl = b & 0xffff;
    return ((al * bl) + (((ah * bl + al * bh) << 16) >>> 0)) | 0;
}

//###### custom rng class, constuctor and methods
function gen_random(self) {
    self.seed |= 0;
    self.seed = self.seed + 0x9e3779b9 | 0;
    let t = self.seed ^ self.seed >>> 16;
    t = imul(t, 0x21f0aaad);
    t = t ^ t >>> 15;
    t = imul(t, 0x735a2d97);
    return ((t = t ^ t >>> 15) >>> 0) / 4294967296;
}
function gen_range(self, floor, ceil) {
    return (gen_random(self) * (ceil - floor)) + floor;
}
function set_seed(self, seed) {
    self.seed = seed;
}
function construct_rng(seed) {
    return { seed: seed, gen: gen_random, gen_range: gen_range, set_seed: set_seed };
}
//######
