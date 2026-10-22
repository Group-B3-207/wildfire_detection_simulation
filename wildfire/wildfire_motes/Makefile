CONTIKI_PROJECT = base_station sensor_node central_server 
all: $(CONTIKI_PROJECT)

PLATFORMS_EXCLUDE += sky z1

PROJECT_SOURCEFILES += base_station_module.cpp
PROJECT_SOURCEFILES += bs_shared.c 

CONTIKI = ../..

#0 for original, 1 for standard, 2 for malicious
CHOSEN_NET = 1

include $(CONTIKI)/Makefile.include
