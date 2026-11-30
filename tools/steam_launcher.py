"""Entry point for the self-contained Steam player ZIP."""

from player_setup import main

if __name__ == "__main__":
    raise SystemExit(main(portable=True))
