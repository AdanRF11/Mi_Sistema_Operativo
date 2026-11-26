import re
import subprocess
import sys

output = subprocess.check_output(
    ["avr-size", "-A", sys.argv[1]], text=True
)
sizes = {}
for line in output.splitlines():
    match = re.match(r"(\.\S+)\s+(\d+)", line)
    if match:
        sizes[match.group(1)] = int(match.group(2))

ram = sizes.get(".data", 0) + sizes.get(".bss", 0) + sizes.get(".noinit", 0)
flash = sizes.get(".text", 0) + sizes.get(".data", 0)

print(output)
print(f"SRAM estatica: {ram}/2048 bytes")
print(f"Flash aproximada: {flash}/32256 bytes")

if ram > 1792:
    raise SystemExit(
        "ERROR: queda menos de 256 bytes para el arranque. Revisar memoria."
    )
if flash > 32256:
    raise SystemExit(
        "ERROR: excede el espacio elegido para Uno con bootloader de 512 bytes."
    )
