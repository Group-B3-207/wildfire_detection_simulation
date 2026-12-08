import json
import os
import re
import subprocess
from collections import Counter
from collections.abc import Iterator
from dataclasses import dataclass
from pathlib import Path

from JSON_generator import generate_json

REPO = Path(__file__).resolve().parent.parent
COOJA_DIR = REPO / "tools" / "cooja"
COOJA_JAR = COOJA_DIR / "build" / "libs" / "cooja-full.jar"
JAVA = str(Path.home() / ".gradle" / "jdks" / "azul_systems__inc_-25-amd64-linux.2" / "bin" / "java")
CSC = REPO / "simulacio.csc"
OUT = REPO / "resultats"

TOTAL_SIMULATIONS = 5

CONFIG_ENV_VAR = "WILDFIRE_CONFIG"
COOJA_TESTLOG = "COOJA.testlog"
COOJA_CONSOLE_LOG = "cooja_console.txt"

PARSE_TAG = "[PARSE]"
MICROSECONDS_PER_SECOND = 1_000_000
MAX_QUESTION_CHARACTERS = 4000
MIN_PACKAGES_CHARACTERS = 1000
SOURCE_PATTERN = re.compile(r"\bsrc=(\d+)")
SUMMARY_HEADER = "messages_received_before_these_packages:"
PACKAGES_HEADER = "packages_received:"
QUESTION_KEY = "question"
ANSWER_KEY = "answer"


def simulation_name(n: int) -> str:
    return f"simulation_{n:04d}"


def build_cooja_command(run_dir: Path, seed: int) -> list[str]:
    return [
        JAVA, "-Xmx2g", "--enable-native-access=ALL-UNNAMED",
        "-jar", str(COOJA_JAR),
        "--no-gui",
        f"--cooja={COOJA_DIR}",
        f"--contiki={REPO}",
        f"--logdir={run_dir}",
        f"--random-seed={seed}",
        str(CSC),
    ]


def environment_with_config(config_path: Path) -> dict[str, str]:
    return {**os.environ, CONFIG_ENV_VAR: str(config_path)}


def run_cooja(command: list[str], environment: dict[str, str], console_log: Path) -> bool:
    with console_log.open("w") as console:
        result = subprocess.run(
            command,
            cwd=REPO,
            env=environment,
            stdout=console,
            stderr=subprocess.STDOUT,
        )
    return result.returncode == 0


@dataclass(frozen=True)
class Package:
    seconds: float
    source_node: int | None
    text: str


def parse_package(line: str) -> Package | None:
    fields = line.rstrip("\n").split("\t", 2)
    if len(fields) != 3 or not fields[0].isdigit():
        return None
    time_us, base_station, message = fields
    seconds = int(time_us) / MICROSECONDS_PER_SECOND
    package_fields = message.split(": ", 1)[-1]
    source = SOURCE_PATTERN.search(message)
    return Package(
        seconds=seconds,
        source_node=int(source.group(1)) if source else None,
        text=f"t={seconds:.3f},bs={base_station},{package_fields}",
    )


def read_packages(testlog: Path) -> Iterator[Package]:
    with testlog.open() as log:
        for line in log:
            package = parse_package(line) if PARSE_TAG in line else None
            if package is not None:
                yield package


def format_summary(messages_per_node: Counter) -> str:
    return "\n".join([
        SUMMARY_HEADER,
        *(f"- node_{node_id}: {messages_per_node[node_id]} messages" for node_id in sorted(messages_per_node)),
    ])


def packages_budget(summary: str) -> int:
    return max(MAX_QUESTION_CHARACTERS - len(summary), MIN_PACKAGES_CHARACTERS)


def take_packages(packages: Iterator[Package], first: Package, character_budget: int) -> tuple[list[Package], Package | None]:
    taken = [first]
    used_characters = len(first.text)
    for package in packages:
        used_characters += len(package.text) + 1
        if used_characters > character_budget:
            return taken, package
        taken.append(package)
    return taken, None


def active_attackers(config: dict, at_seconds: float) -> list[dict]:
    started = [attacker for attacker in config["attackers"] if attacker["attack_start"] <= at_seconds]
    return sorted(started, key=lambda attacker: attacker["attack_start"])


def format_question(summary: str, packages: list[Package]) -> str:
    return "\n".join([summary, PACKAGES_HEADER, *(package.text for package in packages)])


def format_answer(attackers: list[dict]) -> str:
    lines = [f"active_attackers={len(attackers)}"]
    for attacker in attackers:
        lines.append(
            f"node={attacker['node']},type={attacker['type']},attack_start={attacker['attack_start']}"
        )
    return "\n".join(lines)


def write_question_answers(testlog: Path, config: dict, destination: Path) -> None:
    messages_per_node: Counter = Counter()
    packages = read_packages(testlog)
    next_package = next(packages, None)
    with destination.open("w") as question_answers:
        while next_package is not None:
            summary = format_summary(messages_per_node)
            set_packages, next_package = take_packages(packages, next_package, packages_budget(summary))
            pair = {
                QUESTION_KEY: format_question(summary, set_packages),
                ANSWER_KEY: format_answer(active_attackers(config, set_packages[-1].seconds)),
            }
            question_answers.write(json.dumps(pair) + "\n")
            messages_per_node.update(
                package.source_node for package in set_packages if package.source_node is not None
            )


def run_simulation(n: int, config: dict, config_path: Path) -> bool:
    name = simulation_name(n)
    run_dir = OUT / name
    run_dir.mkdir(parents=True, exist_ok=True)

    succeeded = run_cooja(
        build_cooja_command(run_dir, config["seed"]),
        environment_with_config(config_path),
        run_dir / COOJA_CONSOLE_LOG,
    )
    if succeeded:
        write_question_answers(run_dir / COOJA_TESTLOG, config, OUT / f"{name}.jsonl")
    return succeeded


def main(total_simulations: int) -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    for n in range(total_simulations):
        config = generate_json()
        config_path = OUT / f"{simulation_name(n)}.json"
        config_path.write_text(json.dumps(config, indent=2))

        succeeded = run_simulation(n, config, config_path)
        print(f"{simulation_name(n)}: {'ok' if succeeded else 'HA FALLAT'}", flush=True)


if __name__ == "__main__":
    main(TOTAL_SIMULATIONS)