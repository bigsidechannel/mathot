"""Boş projeden kendi test varlıklarıyla kodsuz oynanabilir 2D örnek testi."""
import sys

sys.dont_write_bytecode = True

from studio_project_check import main


if __name__ == "__main__":
    sys.exit(main("sample"))
