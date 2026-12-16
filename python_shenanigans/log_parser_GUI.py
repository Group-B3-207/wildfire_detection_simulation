from pathlib import Path
import tkinter as tk
from tkinter import *
 
root=Tk()

# setting the windows size
root.geometry("1000x600")

leftframe = Frame(root)
leftframe.pack(side=LEFT)
rightframe = Frame(root)
rightframe.pack(side=RIGHT)
packet_input_var=tk.StringVar()



base = Path(__file__).resolve().parent


def Run():

    selected_packet=packet_input_var.get()
    
    sensor_node_sent = 0
    sensor_package_forwarded= 0
    base_package_sent = 0
    base_package_forwarded= 0
    central_server_received = 0
    blackhole_dropped = 0

    selective_id_list = []
    sinkhole_id_list = []
    sinkhole_affected_nodes = {}
    packet_timeline = []

    with open(base / "../logs/cooja-123456.log") as f:
        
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
                    if process == '[SENSOR_PACKAGE_FORWARDED]':
                        sensor_package_forwarded += 1
                    if process == '[BLACKHOLE_SENSOR_DROPPED]':
                        blackhole_dropped += 1
                    if process == '[UPDATED_MODES]':
                        if data.find("sinkhole=1") > -1:
                            sinkhole_id_list.append(node_id.split(':')[1])
            if message.split(':')[0] == '[BASE]':
                    node, process, data = message.split(':')
                    if process == '[BASE_PACKAGE_SENT]':
                        base_package_sent += 1
                    if process == '[BASE_PACKAGE_FORWARDED]':
                        base_package_forwarded += 1
                    if process == '[SENSOR_PACKAGE_FORWARDED]':
                        sensor_package_forwarded += 1
                    if process == '[BLACKHOLE_SENSOR_DROPPED]':
                        blackhole_dropped += 1
                    if process == '[UPDATED_MODES]':
                        if data.find("sinkhole=1") > -1:
                            sinkhole_id_list.append(node_id.split(':')[1])
                        if data.find("selective=1") > -1:
                            selective_id_list.append(node_id.split(':')[1])
            if message.split(':')[0] == '[CENTRAL]':
                    node, process, data = message.split(':')
                    if process == '[BASE_PACKAGE_RECEIVED]':
                        central_server_received += 1
        

            if message.split(':')[2].find("packet_id="+selected_packet+",") > -1:
                packet_timeline.append(line)
            

            node_id_number = node_id.split(':')[1]

            for x in sinkhole_id_list: sinkhole_affected_nodes.setdefault(x,[])
            for x in sinkhole_id_list:
                if message.split(':')[2].find("parent="+str(x)+",") > -1:
                    try: sinkhole_affected_nodes[x].index(node_id_number)
                    except ValueError: sinkhole_affected_nodes[x].append(node_id_number)
            
            #idk how it works anymore it just does
    
    temp = 0
    for x in packet_timeline:
        print_label = tk.Label(rightframe, text=x, font=('calibre',10), wraplength=800)
        print_label.grid(row=temp,column=3, pady=2)
        temp+=1


    sinkholes_label = tk.Label(leftframe, text = f"nodes affected by sinkhole, either indirectly or directly: {sinkhole_affected_nodes}", font=('calibre',10), wraplength=300, justify='left')
    selective_fw_label = tk.Label(leftframe, text = f"selective forwarding nodes: {selective_id_list}", font=('calibre',10))
    packages_label = tk.Label(leftframe, text = f"packages sent: {base_package_sent + sensor_node_sent}, packages forwarded: {base_package_forwarded + sensor_package_forwarded}, central server received: {central_server_received}, blackhole dropped: {blackhole_dropped}", font=('calibre',10), wraplength=300, justify='left')
    sinkholes_label.grid(row=5,column=1,pady=2)
    selective_fw_label.grid(row=6,column=1,pady=2)
    packages_label.grid(row=7,column=1,pady=2)


packet_label = tk.Label(leftframe, text = 'Find packets with ID:', font=('calibre',10, 'bold'))
packet_id_entry = tk.Entry(leftframe,textvariable = packet_input_var, font=('calibre',10,'normal'))


run_btn=tk.Button(leftframe,text = 'Run', command = Run)

packet_label.grid(row=0,column=1)
packet_id_entry.grid(row=1,column=1)
run_btn.grid(row=2,column=1,pady=5)


#Run()

root.mainloop()


#new packet structure:
#01:01.958    ID:1    [CENTRAL]:[IDS_REPORT]: parent=0,id=20,rank=677,parent=10,nbr_count=3,nbrs=[1,722|10,498|13,699]

