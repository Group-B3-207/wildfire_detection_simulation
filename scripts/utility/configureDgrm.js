var DirectedGraphMedium = Java.type("org.contikios.cooja.radiomediums.DirectedGraphMedium");
var DGRMDestinationRadio = Java.type("org.contikios.cooja.radiomediums.DGRMDestinationRadio");
var radioMedium = sim.getRadioMedium();
var JavaRandom = Java.type("java.util.Random");
var JavaMath = Java.type("java.lang.Math");
var rng = new JavaRandom(12345); // Fixed seed for reproducible Cooja simulations

// Cache normalized fading (mean=0, std=1) per unordered pair so obstacles are reciprocal
var pairFadingZ = {};

function get_symmetric_z(x, y) {
    let minIdx = Math.min(x, y);
    let maxIdx = Math.max(x, y);
    let key = minIdx + "_" + maxIdx;
    if (pairFadingZ[key] === undefined) {
        pairFadingZ[key] = rng.nextGaussian();
    }
    return pairFadingZ[key];
}

function get_rssi(tx, g, pl, n, shadow, distance, z_score) {
    let d = Math.max(distance, 1.0);
    let fading = (shadow > 0) ? (z_score * shadow) : 0.0;
    let path_loss = pl + 10.0 * n * JavaMath.log10(d);
    return (tx + g) - path_loss + fading;
}

function get_link_prob(rssi, rssi_thresh, k) {
    let exponent = Math.max(Math.min(-k * (rssi - rssi_thresh), 500.0), -500.0);
    return 1.0 / (1.0 + JavaMath.exp(exponent));
}
let fsk_values = {
    "ss": {
        tx: 14.0, g: 0.0,
        pl: 31.2, shadow: 1.5,
        rssi_tresh: -108, n: 3.8, k: 1.2
    },
    "sb": {
        tx: 14.0, g: 0.0,
        pl: 31.2, shadow: 1.5,
        //rssi_tresh: -108, n: 3.5, k: 1.2

        rssi_tresh: -108, n: 3.8, k: 1.2
    },
    "bs": {
        tx: 14.0, g: 0.0,
        pl: 31.2, shadow: 1.5,
        //rssi_tresh: -108, n: 3.5, k: 1.2

        rssi_tresh: -108, n: 3.8, k: 1.2
    }
};

function configureDGRM(motes) {
    if (radioMedium.class != DirectedGraphMedium.class) {
        return;
    }

    // Reset cache if configureDGRM is called multiple times
    pairFadingZ = {};

    for (let x = 0; x < motes.length; x++) {
        for (let y = 0; y < motes.length; y++) {
            if (x == y) {
                continue;
            }

            let srcMote = motes[x];
            let dstMote = motes[y];
            let profileKey = null;

            if ((srcMote.type == 1 && dstMote.type == 0) || (srcMote.type == 0 && dstMote.type == 1)) {
                let srcRadio = srcMote.mote.getInterfaces().getRadio();
                let dstRadio = dstMote.mote.getInterfaces().getRadio();
                let dstDGRM = new DGRMDestinationRadio(dstRadio);

                dstDGRM.signal = -40.0;
                dstDGRM.ratio = 1.0;

                let newEdge = new DirectedGraphMedium.Edge(srcRadio, dstDGRM);
                radioMedium.addEdge(newEdge);

                continue;
            }

            if (srcMote.type == 2 && dstMote.type == 2) {
                profileKey = "ss";
            } else if (srcMote.type == 1 && dstMote.type == 2) {
                profileKey = "bs";
            } else if (srcMote.type == 2 && dstMote.type == 1) {
                profileKey = "sb";
            } else {
                continue;
            }

            let cfg = fsk_values[profileKey];
            let distance = JavaMath.sqrt(
                JavaMath.pow(srcMote.x - dstMote.x, 2.0) +
                JavaMath.pow(srcMote.y - dstMote.y, 2.0)
            );

            // Reuse the exact same physical obstacle draw for x->y and y->x
            let z = get_symmetric_z(x, y);
            let rssi = get_rssi(cfg.tx, cfg.g, cfg.pl, cfg.n, cfg.shadow, distance, z);
            let prob = get_link_prob(rssi, cfg.rssi_tresh, cfg.k);

            if (prob < 0.001) {
                continue;
            }

            let srcRadio = srcMote.mote.getInterfaces().getRadio();
            let dstRadio = dstMote.mote.getInterfaces().getRadio();
            let dstDGRM = new DGRMDestinationRadio(dstRadio);

            dstDGRM.signal = rssi;
            dstDGRM.ratio = prob;

            let newEdge = new DirectedGraphMedium.Edge(srcRadio, dstDGRM);
            radioMedium.addEdge(newEdge);
        }
    }
}

