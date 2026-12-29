"""Türkçe ve boşluk içeren dizinde boş proje oluşturma, taşıma ve yeniden açma."""
import sys

sys.dont_write_bytecode = True

from studio_project_check import main


if __name__ == "__main__":
    sys.exit(main("project"))
