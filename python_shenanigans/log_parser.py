
log = []
emergencies = 0
sensor_node_sent = 0
base_station_sent = 0
central_server_received = 0

with open('wildfire/logging/loglistener.txt') as f:
    for line in f:
        line = line.strip()
        if not line:
            continue

        timestamp, node, message = line.split('\t', 2)
        if message[0] == '1':
            sensor_node_sent += 1
            msg = message.split('sent package ')
            msg = msg[1].split(': ')
            for i in msg:
                x = i.split(', ')
                
                try: int(x[0])
                except:continue

        if message.split(', ')[0] == "Emergency detected":
            emergencies += 1
        if message[0] == '2':
            base_station_sent += 1
        if message[0] == '3':
            central_server += 1
print(emergencies, sensor_node_sent, base_station_sent, central_server_received)




"""
log = []

with open('wildfire/logging/loglistener.txt') as f:
    lines = f.readlines()
    

    
    for line in lines:        
        values = line.split("\t")
        br = values[2].split("\n")
        br = br[0].split(": ")
        br.pop(0)
        
        nmbrs = []
        for i in br:
            try:
                hi = int(i.split(", ")[0])
                nmbrs.append(hi)
            except:
                print("hi")
        print(nmbrs)
"""

""" printf("1 sent package temp: %u, hum: %u, max_temp: %u, "
         "low_hum: %u, emergency: %u\n",
         out_data.temperature_value,
         out_data.humidity_value, out_data.max_temperature_value,
         out_data.min_humidity_value, out_data.emergency_code);"""

"""printf("2 sent package avg temp: %u, avg hum: %u, min hum: %u, max temp: %u\n",
             callback_ctxt.out_packet.avg_temperature_value,
             callback_ctxt.out_packet.avg_humidity_value,
             callback_ctxt.out_packet.min_humidity_value,
             callback_ctxt.out_packet.max_temperature_value);"""

"""printf("3 received package source: %lu, data_amount: %lu, emergency_code: %lu, "
            "avg_humidity: %lu, avg_temperature: %lu, min_humidity: %lu, max_temperature: %lu, "
            "jump_counter: %lu\n",
          (unsigned long)packet.header.node_id, (unsigned long)packet.data_amount, (unsigned long)packet.emergency_code,
          (unsigned long)packet.avg_humidity_value, (unsigned long)packet.avg_temperature_value, (unsigned long)packet.min_humidity_value,
          (unsigned long)packet.max_temperature_value, (unsigned long)packet.jump_counter);"""