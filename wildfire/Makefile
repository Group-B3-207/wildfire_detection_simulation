CONTIKI_PROJECT = central_server sensor_node test base_station

all: $(CONTIKI_PROJECT)

PLATFORMS_EXCLUDE += sky z1


PROJECTDIRS += os_wrappers/udp_package_forwarding
PROJECTDIRS += os_wrappers/rpl_dag
PROJECTDIRS += os_wrappers/registry
PROJECTDIRS += os_wrappers/ids/common
PROJECTDIRS += os_wrappers/ids/blackhole
PROJECTDIRS += os_wrappers/ids
PROJECTDIRS += helpers

PROJECT_SOURCEFILES += package_forward_callbacks.c
PROJECT_SOURCEFILES += base_station_package_forward_callback.c
PROJECT_SOURCEFILES += dio_info.c
PROJECT_SOURCEFILES += logger.c
PROJECT_SOURCEFILES += common.c
PROJECT_SOURCEFILES += node_registry.c
#PROJECT_SOURCEFILES += serial_parser.c
PROJECT_SOURCEFILES += ids_consensus.c
PROJECT_SOURCEFILES += blackhole_watchdog.c
PROJECT_SOURCEFILES += logger.c 
PROJECT_SOURCEFILES += common.c 
PROJECT_SOURCEFILES += ids_report.c
PROJECT_SOURCEFILES += ids_store.c
PROJECT_SOURCEFILES += sinkhole_detect.c

CONTIKI = ../

#0 for original, 1 for standard, 2 for malicious
CHOSEN_NET = 1

include $(CONTIKI)/Makefile.include
