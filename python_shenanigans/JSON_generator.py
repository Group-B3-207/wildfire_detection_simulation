import random
attack_types= ["blackhole", "selective_forwarding"]

def generate_attackers(total_attackers, total_nodes, duration_seconds, amount_bs):
    available_ids= list(range((2 + amount_bs), (2 + amount_bs + total_nodes))) #CS és node 1, 3 base_stations (per exemple) per tant el primer node serà el número 5 (2 + amount bs)
    attackers= []
    for attacker in range(total_attackers):
        node_id= random.choice(available_ids)
        attack= random.choice(attack_types)
        available_ids.remove(node_id)
        attackers.append({"node": node_id, "type": attack, "attack_start": random.randint(500, duration_seconds - 5000)})
    return attackers

def generate_json():
    duration_seconds= random.randint(14400, 86400)
    amount_bs= 1
    seed = random.SystemRandom().randrange(2 ** 31)
    rng = random.Random(seed)
    total_nodes= random.randint(5, 20)
    total_attackers= random.randint(0, int(total_nodes/2))
    attackers= generate_attackers(total_attackers, total_nodes, duration_seconds, amount_bs)

    simulation_config = {
        "duration_seconds": duration_seconds,
        "base_station": amount_bs,
        "seed": seed,
        "sensors": total_nodes,
        "attackers": attackers
    }
    return simulation_config