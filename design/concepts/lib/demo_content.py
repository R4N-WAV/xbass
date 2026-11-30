"""Example browser content shared by every concept (original working names from
the research dossier, section 25.3). Same data in every render so concepts are
compared on design, not on content."""

CATEGORIES = ["ALL", "SUB", "808", "ANALOG", "REESE", "PLUCK", "GROWL", "FM", "EXP"]
ACTIVE_CATEGORY = "ALL"

# name, category tag, short descriptor, favourite
PRESETS = [
    ("Bedrock", "SUB", "clean centred foundation", True),
    ("Low Signal", "SUB", "harmonic-assisted sub", False),
    ("Night Shift", "808", "smooth long 808", False),
    ("Drop Point", "808", "pronounced pitch drop", True),
    ("Concrete 808", "808", "dense harmonic body", False),
    ("Short Fuse", "808", "short percussive", False),
    ("Warm Circuit", "ANALOG", "round saw / triangle", True),
    ("Filter Memory", "ANALOG", "envelope filter", False),
    ("Rubber Form", "ANALOG", "pulse-width movement", False),
    ("Twin Current", "REESE", "detuned dual osc", False),
    ("Dark Rotor", "REESE", "slow moving reese", True),
    ("Split Matter", "REESE", "mono sub, wide top", False),
    ("Pick Attack", "PLUCK", "short transient body", False),
    ("Dry Knock", "PLUCK", "tight short hit", False),
    ("Acid Bloom", "GROWL", "resonant driven", False),
    ("Split Jaw", "GROWL", "clean sub, gritty top", True),
    ("Alloy", "FM", "stable metallic FM", False),
    ("Hollow Alloy", "FM", "hollow FM body", False),
    ("Sideband", "FM", "moving FM texture", False),
    ("Ghost Fundamental", "EXP", "harmonic-led sub", False),
]
SELECTED = 3  # "Drop Point"

MACROS = [("WEIGHT", 0.72, "72%"), ("BITE", 0.38, "38%"), ("MOTION", 0.55, "55%")]
OUTPUT = (0.62, "-3.0 dB")
NOTE = ("A1", "55.0 Hz")
SECTIONS = ["SOURCE", "SUB", "SHAPE", "MOVE", "DRIVE"]
