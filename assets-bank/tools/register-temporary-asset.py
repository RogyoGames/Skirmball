"""register through the common production pipeline."""
import sys
sys.dont_write_bytecode = True
from production.cli import main
if __name__ == "__main__":
    main("register")
