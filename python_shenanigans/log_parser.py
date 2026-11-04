log = []

with open('data.txt') as f:
    lines = f.readlines()
    

    
    for line in lines:
        line.strip
        values = line.split(": ")
        if line[0] == "1": #sensor node
            print("hi")
            
        if line[0] == "2": #base station
            print("hello")
            
        if line[0] == "3": #central server
            print("balls")
        


""" printf("1 sent package temp: %u, hum: %u, max_temp: %u, "
         "low_hum: %u, emergency: %u\n",
         out_data.temperature_value,
         out_data.humidity_value, out_data.max_temperature_value,
         out_data.min_humidity_value, out_data.emergency_code);"""
