from pathlib import Path
import numpy as np
import matplotlib.pyplot as plt

base = Path(__file__).resolve().parent


sensor_node_sent = 0
sensor_package_forwarded= 0
base_package_sent = 0
base_package_forwarded= 0
central_server_received = 0
Emergencies_received = 0

blackhole_dropped = 0

times_sent = []
times_received = []

selective_id_list = []

sinkhole_id_list = []
sinkhole_affected_nodes = {}
path_name = "../logs/Baseline/20/cooja-555 (2).log"

packet_timeline = []

routes = []


with open(base / path_name) as f:
    user_input = 'hi'
    #input("Find packet: ")
    find_packet = 0
    try: find_packet = int(user_input)
    except ValueError: print("Not a valid number")


    for line in f:
        line = line.strip()
        if not line:
            continue
        if len(line.split('\t', 2)) != 3:
            continue

        timestamp, node_id, message = line.split('\t', 2)
        if len(message.split(':')) != 3:
            continue
        
        if message.split(':')[0] == '[SENSOR]':
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_SENT]':
                    sensor_node_sent += 1
                    try: times_sent.append(int(timestamp.split(':')[2]))
                    except ValueError:
                        print("please use a valid timestamp")
                        exit()
                elif process == '[SENSOR_PACKAGE_FORWARDED]':
                    sensor_package_forwarded += 1
                elif process == '[BLACKHOLE_SENSOR_DROPPED]':
                    blackhole_dropped += 1
                elif process == '[UPDATED_MODES]':
                    if data.find("sinkhole=1") > -1:
                        sinkhole_id_list.append(node_id.split(':')[1])
                elif process == '[DIO_RECEIVED]':
                    routes.append(data[data.find('route=[')+ 7 : data.find('],b')] + data[data.find('from=')+5:data.find(',r')])
                    backupstart = data.find('backup=[') + 8
                    routes.append(data[backupstart : data.find(']',backupstart)] + data[data.find('from=')+5:data.find(',r')])
                    
        elif message.split(':')[0] == '[BASE]':
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_SENT]':
                    sensor_package_sent += 1
                elif process == '[SENSOR_PACKAGE_FORWARDED]':
                    sensor_package_forwarded += 1
                elif process == '[BLACKHOLE_SENSOR_DROPPED]':
                    blackhole_dropped += 1
                elif process == '[UPDATED_MODES]':
                    if data.find("sinkhole=1") > -1:
                        sinkhole_id_list.append(node_id.split(':')[1])
                    if data.find("selective=1") > -1:
                        selective_id_list.append(node_id.split(':')[1])
                        
        elif message.split(':')[0] == '[CENTRAL]':
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_RECEIVED]':
                    central_server_received += 1
                    if data.find('code=1') > -1:
                        Emergencies_received+=1
                    try: times_received.append(int(timestamp.split(':')[2]))
                    except ValueError:
                        print("please use a valid timestamp")
                        exit()
                
    
        if message.split(':')[2].find("packet_id="+user_input+",") > -1:
            packet_timeline.append(line)

        node_id_number = node_id.split(':')[1]

        for x in sinkhole_id_list: sinkhole_affected_nodes.setdefault(x,[])
        for x in sinkhole_id_list:
            if message.split(':')[2].find("parent="+str(x)+",") > -1:
                try: sinkhole_affected_nodes[x].index(node_id_number)
                except ValueError: sinkhole_affected_nodes[x].append(node_id_number)
        
        #idk how it works anymore it just does
        
routelengths = []
routes = list(dict.fromkeys(routes))

print(f"routes:{routes}")
for x in routes:
    templist = []
    for i in x.split(','):
        try: templist.append(int(i))
        except ValueError:continue
    if len(templist) < 1:
        continue
    routelengths.append(len(templist))
    
avg_route_len = 0
longest_route_len = 0
for x in routelengths:
    avg_route_len = avg_route_len + x
    if longest_route_len < x:
        longest_route_len = x
avg_route_len = avg_route_len/len(routelengths)
for x in packet_timeline:
    print(x)
print(' ')
print(f"file:{path_name}")
#print(f"routelengths:{routelengths}")
print(f"average route length: {avg_route_len}")
print(f"longest route length: {longest_route_len}")
print(f"packages sent: {base_package_sent + sensor_node_sent}, packages forwarded: {base_package_forwarded + sensor_package_forwarded}, central server received: {central_server_received}, blackhole dropped: {blackhole_dropped}")
print(f"sinkholes: {sinkhole_id_list}")
print(f"selective forwarding nodes: {selective_id_list}")
print(f"nodes affected by sinkhole, either indirectly or directly: {sinkhole_affected_nodes}")


lo = min(min(times_sent), min(times_received))
hi = max(max(times_sent), max(times_received))
bins = np.linspace(lo, hi, 100)          # shared bins so the lines are comparable
centers = (bins[:-1] + bins[1:]) / 2

sent_counts, _ = np.histogram(times_sent, bins=bins)
recv_counts, _ = np.histogram(times_received, bins=bins)

bin_width = bins[1] - bins[0]          # seconds per bin

sent_rate = sent_counts / bin_width
recv_rate = recv_counts / bin_width

plt.plot(centers, sent_rate, label="Sent")
plt.plot(centers, recv_rate, label="Received")

plt.xlabel("Time (seconds)")
plt.ylabel("Packets per second")
plt.title("Packet rate over time")
plt.legend()
plt.grid(True, alpha=0.3)
plt.show()