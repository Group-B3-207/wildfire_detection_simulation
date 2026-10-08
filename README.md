# HELLO!!!

./wildfire - custom motes for intrusion detection. 
./wildfire/wildfire_motes - motes for wildfire detection, so sensor node, base station and central server
./wildfire/attack_motes - malicious nodes that is to perform attacks on wildfire motes

./os/net/routing/rpl-lite - normal routing with RPL.
./os/net/routing/cust_rpl - custom RPL implementation, used by attack motes. is needed to listen to promiscuous mode,
and faking ipv6 packets. right now is just a fork of rpl-lite

cpp is very scuffed. has to create module in cpp, but main file is c. not able to use any contiki macros, and not able to use any cpp functions. 
