"""Locate optional private annotation tables without moving user data."""
from pathlib import Path

DM = Path(__file__).resolve().parents[1]
TABLES = ("comments.tsv", "oldnames.tsv")


def table_path(name):
    if name not in TABLES:
        raise ValueError("Unknown annotation table: " + name)
    current = DM / "tools" / "annot" / name
    legacy = DM / "ios" / "tools" / "annot" / name
    if current.exists() and legacy.exists():
        raise ValueError("Annotation table exists in both current and legacy locations: " + name)
    return legacy if legacy.exists() else current
