/*
 * Cooja "Simulation script editor" script.
 * Writes the CSV lines of the base station to a file on disk.
 *
 * - BS_ID: Cooja mote ID of the base station.
 * - OUT:   if you run Cooja inside Docker (contiker), use a path inside the
 *          mounted volume (e.g. /home/user/contiki-ng/...) so the file
 *          shows up on your computer.
 */
TIMEOUT(3600000);            /* simulated ms; the script stops after this */

var BS_ID = 1;
var OUT = "/home/janro/simulations/packets.csv";

var fw = new java.io.FileWriter(OUT);   /* use (OUT, true) to append */
var headerWritten = false;

while (true) {
  YIELD();
  if (id != BS_ID) continue;

  if (msg.startsWith("CSVHDR,") && !headerWritten) {
    fw.write("sim_time_us," + msg.substring(7) + "\n");
    headerWritten = true;
  } else if (msg.startsWith("CSV,")) {
    /* time = Cooja simulated time in microseconds (more precise than clock_time) */
    fw.write(time + "," + msg.substring(4) + "\n");
    fw.flush();
  }
}
