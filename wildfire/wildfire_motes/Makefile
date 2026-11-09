CONTIKI_PROJECT = base_station sensor_node central_server 
all: $(CONTIKI_PROJECT)

PLATFORMS_EXCLUDE += sky z1

PROJECT_SOURCEFILES += base_station_module.cpp
PROJECT_SOURCEFILES += bs_shared.c 
PROJECT_SOURCEFILES += sniffer-csv.c

CONTIKI = ../..

#1 for custom, 0 for RPL-LITE
ROUTING_CUSTOM = 0

include $(CONTIKI)/Makefile.include
