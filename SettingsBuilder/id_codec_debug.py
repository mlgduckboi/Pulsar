"""Debug ID generator.

Writes every hexadecimal ID from 0x62000 through 0x6FFFF (inclusive),
with the ID itself as its text value. Output uses the same tab-separated
`ID\t= text` format as id_codec.py.

Usage:
    python id_codec_debug.py [output_path]

If PulsarBMG.txt exists in the current directory, its contents are copied
first, matching the original id_codec.py output behavior.
"""

from pathlib import Path
import sys

START_ID = 0x62000
END_ID = 0x6FFFF


def generate_debug_text() -> str:
    return "\n".join(
        f"{value:05x}\t= {value:05x}"
        for value in range(START_ID, END_ID + 1)
    )


def main() -> None:
    out_path = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("output_ids.txt")

    parts = []
    header_path = Path("PulsarBMG.txt")
    if header_path.is_file():
        parts.append(header_path.read_text(encoding="utf-8"))

    parts.append(generate_debug_text())
    out_path.write_text("\n".join(parts) + "\n", encoding="utf-8")

    count = END_ID - START_ID + 1
    print(f"Wrote {count} debug IDs (0x{START_ID:05x}-0x{END_ID:05x}) to {out_path}")


if __name__ == "__main__":
    main()
