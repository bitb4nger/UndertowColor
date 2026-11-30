"""Undertow Color's box art for the CHGame SD menu (docs/cart.png).

The picture is painted in tools/color/screens.py (boxart()), with the same kit
as the title screen; `chgame boxart` in this folder, or running this file,
writes docs/cart.png.
"""
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "color"))
import screens  # noqa: E402


def draw():
    return screens.boxart_image(screens.boxart())


if __name__ == "__main__":
    draw().save(HERE.parent / "docs" / "cart.png")
