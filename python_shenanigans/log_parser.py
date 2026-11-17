from pathlib import Path

base = Path(__file__).resolve().parent


sensor_node_sent = 0
sensor_package_forwarded= 0
base_package_sent = 0
base_package_forwarded= 0
central_server_received = 0

with open(base / "../logs/loglistener.txt") as f:
    for line in f:
        line = line.strip()
        if not line:
            continue
        
        if len(line.split('\t', 2)) == 3:
            timestamp, node, message = line.split('\t', 2)
            
            if message.split(':')[0] == '[SENSOR]' and len(message.split(':')) == 3:
                node, process, data = message.split(':')
                if process == '[SENSOR_PACKAGE_SENT]':
                    sensor_node_sent += 1
                if process == '[SENSOR_PACKAGE_FORWARDED]':
                       sensor_package_forwarded += 1
        if message.split(':')[0] == '[BASE]' and len(message.split(':')) == 3:
                        node, process, data = message.split(':')
                        if process == '[BASE_PACKAGE_SENT]':
                            base_package_sent += 1
                        if process == '[BASE_PACKAGE_FORWARDED]':
                            base_package_forwarded += 1
                        if process == '[SENSOR_PACKAGE_FORWARDED]':
                            sensor_package_forwarded += 1
                            
        if message.split(':')[0] == '[CENTRAL]' and len(message.split(':')) == 3:
                                node, process, data = message.split(':')
                                if process == '[BASE_PACKAGE_RECEIVED]':
                                    central_server_received += 1


packages_dropped = sensor_node_sent - central_server_received
print(f"packages dropped: {packages_dropped}")
print(f"packages sent: {base_package_sent + sensor_node_sent}, packages forwarded: {base_package_forwarded + sensor_package_forwarded}, central server received: {central_server_received} \n")




"""To Do
parser:
amount of packages received in duration
amount of packages forwarded in duration
amount of packages sent in duration
amount of packages arrive at central server
amount of packages dropped by selective
amount of packages dropped by blackhole

a way to print out the life of a package, 
there is a unique package id, so you can tell who originally sent it, 
and where it ended up

"""