from pathlib import Path
import sys
import numpy as np
import matplotlib.pyplot as plt

base = Path(__file__).resolve().parent

# Folder with all the runs to average. Change this, or pass a folder as an argument:
#   python analyze_logs.py
folder = base / "../logs/baseline_w_atkcs/all/20p/30"
if len(sys.argv) > 1:
    folder = Path(sys.argv[1])

N_BINS = 100               # number of time bins for the rate graph
SHOW_INDIVIDUAL_RUNS = False  # True = also draw each file as a faint line


def parse_log(path):
    """Parse one log file and return its counts, timestamps and route info."""
    sensor_node_sent = 0
    sensor_package_forwarded = 0
    base_package_sent = 0
    base_package_forwarded = 0
    central_server_received = 0
    emergencies_received = 0
    emergencies_sent = 0
    blackhole_dropped = 0
    selective_f_dropped = 0

    times_sent = []
    times_received = []
    selective_id_list = []
    sinkhole_id_list = []
    sinkhole_affected_nodes = {}
    routes = []

    with open(path) as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if len(line.split('\t', 2)) != 3:
                continue

            timestamp, node_id, message = line.split('\t', 2)
            if len(message.split(':')) < 3:
                continue

            kind = message.split(':')[0]
            if kind.find('SELECTIVE_F') != -1:
                print(line)
                selective_f_dropped += 1

            elif kind == '[SENSOR]':
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_SENT]':
                    sensor_node_sent += 1
                    try:
                        times_sent.append(int(timestamp.split(':')[2]))
                    except ValueError:
                        print(f"{path.name}: invalid timestamp {timestamp!r}")
                        exit()
                    if data.find('code=1') > -1:
                        emergencies_sent += 1
                elif process == '[SENSOR_PACKAGE_FORWARDED]':
                    sensor_package_forwarded += 1
                elif process == '[BLACKHOLE_BASE_DROPPED]':
                    blackhole_dropped += 1
                elif process == '[UPDATED_MODES]':
                    if data.find("sinkhole=1") > -1:
                        sinkhole_id_list.append(node_id.split(':')[1])
                elif process == '[DIO_RECEIVED]':
                    routes.append(data[data.find('route=[') + 7: data.find('],b')] + data[data.find('from=') + 5:data.find(',r')])
                    backupstart = data.find('backup=[') + 8
                    routes.append(data[backupstart: data.find(']', backupstart)] + data[data.find('from=') + 5:data.find(',r')])

            elif kind == '[BASE]':
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_SENT]':
                    base_package_sent += 1
                elif process == '[SENSOR_PACKAGE_FORWARDED]':
                    base_package_forwarded += 1
                elif process == '[BLACKHOLE_BASE_DROPPED]':
                    blackhole_dropped += 1
                elif process == '[UPDATED_MODES]':
                    if data.find("sinkhole=1") > -1:
                        sinkhole_id_list.append(node_id.split(':')[1])
                    if data.find("selective=1") > -1:
                        selective_id_list.append(node_id.split(':')[1])

            elif kind == '[CENTRAL]':
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_RECEIVED]':
                    central_server_received += 1
                    if data.find('code=1') > -1:
                        emergencies_received += 1
                    try:
                        times_received.append(int(timestamp.split(':')[2]))
                    except ValueError:
                        print(f"{path.name}: invalid timestamp {timestamp!r}")
                        exit()

            node_id_number = node_id.split(':')[1]

            for x in sinkhole_id_list:
                sinkhole_affected_nodes.setdefault(x, [])
            for x in sinkhole_id_list:
                if message.split(':')[2].find("parent=" + str(x) + ",") > -1:
                    if node_id_number not in sinkhole_affected_nodes[x]:
                        sinkhole_affected_nodes[x].append(node_id_number)

    # route lengths
    routes = list(dict.fromkeys(routes))
    routelengths = []
    for x in routes:
        templist = []
        for i in x.split(','):
            try:
                templist.append(int(i))
            except ValueError:
                continue
        if templist:
            routelengths.append(len(templist))

    avg_route_len = sum(routelengths) / len(routelengths) if routelengths else 0
    longest_route_len = max(routelengths) if routelengths else 0

    return {
        "stats": {
            "packages sent": base_package_sent + sensor_node_sent,
            "packages forwarded": base_package_forwarded + sensor_package_forwarded,
            "central server received": central_server_received,
            "emergencies received": emergencies_received,
            "emergencies sent": emergencies_sent,
            "blackhole dropped": blackhole_dropped,
            "average route length": avg_route_len,
            "longest route length": longest_route_len,
            "selective f dropped": selective_f_dropped,
        },
        "times_sent": times_sent,
        "times_received": times_received,
        "sinkholes": sinkhole_id_list,
        "selective": selective_id_list,
        "sinkhole_affected": sinkhole_affected_nodes,
    }


# ---------- run every file in the folder ----------
files = sorted(folder.glob("*.log"))
if not files:
    print(f"No .log files found in {folder.resolve()}")
    exit()

results = []
for path in files:
    r = parse_log(path)
    r["name"] = path.name
    results.append(r)

    print(f"--- {path.name}")
    for k, v in r["stats"].items():
        print(f"  {k}: {v}")
    print(f"  sinkholes: {r['sinkholes']}")
    print(f"  selective forwarding nodes: {r['selective']}")
    print(f"  nodes affected by sinkhole: {r['sinkhole_affected']}")

# ---------- averages over all files ----------
print()
print(f"===== AVERAGE OVER {len(results)} FILES in {folder} =====")
for key in results[0]["stats"]:
    values = [r["stats"][key] for r in results]
    print(f"{key}: {np.mean(values):.2f}  (min {min(values)}, max {max(values)})")

# ---------- averaged rate graph ----------
usable = [r for r in results if r["times_sent"] and r["times_received"]]
if len(usable) < len(results):
    skipped = [r["name"] for r in results if r not in usable]
    print(f"\nSkipped in graph (no sent or no received packets): {skipped}")
if not usable:
    exit()

all_times = [t for r in usable for t in r["times_sent"] + r["times_received"]]
lo, hi = min(all_times), max(all_times)
bins = np.linspace(lo, hi, N_BINS + 1)   # same bins for every file
centers = (bins[:-1] + bins[1:]) / 2
bin_width = bins[1] - bins[0]

sent_rates = []
recv_rates = []
for r in usable:
    sent_rate = np.histogram(r["times_sent"], bins=bins)[0] / bin_width
    recv_rate = np.histogram(r["times_received"], bins=bins)[0] / bin_width

    # If this run ended early, don't count the empty time after it ended as "0 packets"
    run_end = max(r["times_sent"] + r["times_received"])
    sent_rate = sent_rate.astype(float)
    recv_rate = recv_rate.astype(float)
    sent_rate[bins[:-1] > run_end] = np.nan
    recv_rate[bins[:-1] > run_end] = np.nan

    sent_rates.append(sent_rate)
    recv_rates.append(recv_rate)

sent_rates = np.array(sent_rates)
recv_rates = np.array(recv_rates)

if SHOW_INDIVIDUAL_RUNS:
    for s, rv in zip(sent_rates, recv_rates):
        plt.plot(centers, s, color="C0", alpha=0.15)
        plt.plot(centers, rv, color="C1", alpha=0.15)

plt.plot(centers, np.nanmean(sent_rates, axis=0), color="C0", label="Sent (average)")
plt.plot(centers, np.nanmean(recv_rates, axis=0), color="C1", label="Received (average)")

plt.xlabel("Time (seconds)")
plt.ylabel("Packets per second")
plt.title(f"Average packet rate over time ({len(usable)} runs)")
plt.legend()
plt.grid(True, alpha=0.3)
plt.show()