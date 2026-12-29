"""Kaydedilmemiş değişiklikleri kapatma, Esc, yükleme ve proje geçişinde koruma."""
import sys

sys.dont_write_bytecode = True

from studio_project_check import main


if __name__ == "__main__":
    sys.exit(main("guard"))
