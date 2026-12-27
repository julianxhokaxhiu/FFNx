import getpass
import json
import os
import re
import subprocess
import sys
from pathlib import Path
from xml.etree import ElementTree


def summonkit_game_paths(home):
    support = home / "Library/Application Support/SummonKit"
    products = (
        ("FFNX_SUMMONKIT_FF7_GAME_PATH", "7th Heaven", "7thWorkshop", "FF7Exe"),
        ("FFNX_SUMMONKIT_FF8_GAME_PATH", "Junction VIII", "J8Workshop", "FF8Exe"),
    )
    paths = {}
    for variable, product, profile, key in products:
        prefix = support / product / "prefix"
        users = prefix / "drive_c/users"
        user = next((name for name in ("crossover", getpass.getuser()) if (users / name).is_dir()), None)
        if user is None:
            continue
        settings = users / user / "AppData/Local/Programs" / product / profile / "settings.xml"
        if not settings.is_file():
            continue
        try:
            executable = ElementTree.parse(settings).getroot().findtext(key, "").strip()
        except (OSError, ElementTree.ParseError) as error:
            print(f"Warning: could not read SummonKit settings {settings}: {error}", file=sys.stderr)
            continue
        if not executable:
            continue
        normalized = executable.replace("\\", "/")
        if re.match(r"^[A-Za-z]:/", normalized):
            drive = normalized[0].lower()
            root = Path("/") if drive == "z" else prefix / f"drive_{drive}"
            game_executable = root / normalized[3:]
        elif normalized.startswith("/"):
            game_executable = Path(normalized)
        else:
            game_executable = prefix / normalized
        if game_executable.is_file():
            paths[variable] = "Z:" + game_executable.parent.resolve().as_posix()
    return paths


def windows_argument(value, workspace, state):
    value = value.replace(state, "R:")
    if value.endswith(workspace):
        return value[: -len(workspace)] + "S:/"
    return value.replace(workspace + "/", "S:/")


def host_value(value, workspace, state):
    if isinstance(value, dict):
        return {key: host_value(item, workspace, state) for key, item in value.items()}
    if isinstance(value, list):
        return [host_value(item, workspace, state) for item in value]
    if not isinstance(value, str):
        return value

    mappings = (
        (r"S:(?=[\\/]|$)", workspace),
        (r"R:(?=[\\/]|$)", state),
    )
    for pattern, replacement in mappings:
        value = re.sub(pattern, lambda _: replacement, value, flags=re.IGNORECASE)
    if state in value or workspace in value:
        value = value.replace("\\", "/")
    return value


def run_cmake(wine, cmake, arguments, workspace, state):
    command = [wine, cmake, *(windows_argument(arg, workspace, state) for arg in arguments)]
    if os.isatty(0):
        return subprocess.run(command).returncode

    # Wine's PowerShell needs a console input handle even when output is piped.
    master, slave = os.openpty()
    try:
        return subprocess.run(command, stdin=slave).returncode
    finally:
        os.close(slave)
        os.close(master)


def main():
    workspace, state, wine, cmake, *arguments = sys.argv[1:]
    for name in ("FFNX_WINE_HOST_SYSTEM", "FFNX_SUMMONKIT_FF7_GAME_PATH", "FFNX_SUMMONKIT_FF8_GAME_PATH"):
        os.environ.pop(name, None)
    if sys.platform == "darwin":
        os.environ["FFNX_WINE_HOST_SYSTEM"] = "Darwin"
        os.environ.update(summonkit_game_paths(Path.home()))
    elif sys.platform == "linux":
        os.environ["FFNX_WINE_HOST_SYSTEM"] = "Linux"
    build_dir = Path(workspace) / ".build"
    binary_dir = build_dir
    for option in ("-B", "--build"):
        if option in arguments:
            binary_dir = Path(arguments[arguments.index(option) + 1])
            break
    binary_dir = binary_dir.resolve()
    if not binary_dir.is_relative_to(build_dir.resolve()):
        raise ValueError(f"Build directory must be inside {build_dir}: {binary_dir}")

    # CMake Tools passes -G, which makes CMake ignore the instance from the environment.
    if "-S" in arguments:
        arguments.append(f"-DCMAKE_GENERATOR_INSTANCE={os.environ['FFNX_VS_INSTANCE']}")

    status = run_cmake(wine, cmake, arguments, workspace, state)
    if status == 0:
        reply_dir = binary_dir / ".cmake/api/v1/reply"
        if reply_dir.exists():
            for reply in reply_dir.glob("*.json"):
                with reply.open(encoding="utf-8") as file:
                    content = host_value(json.load(file), workspace, state)
                temporary = reply.with_suffix(".json.tmp")
                with temporary.open("w", encoding="utf-8") as file:
                    json.dump(content, file, ensure_ascii=False)
                temporary.replace(reply)
    return status


if __name__ == "__main__":
    sys.exit(main())
