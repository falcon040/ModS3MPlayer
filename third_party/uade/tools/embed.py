"""Optional compatibility wrapper; the native generator is the single archive writer."""
from pathlib import Path
import argparse
import subprocess
root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('generator', type=Path, help='path to built uaderesgen executable')
args = parser.parse_args()
subprocess.run([str(args.generator.resolve()), str(root/'resources'), str(root/'generated'/'uade_resources.c')], check=True)
