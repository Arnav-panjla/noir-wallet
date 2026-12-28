"""Launch the Noir V0 desktop companion."""

from __future__ import annotations

import argparse

from .ui import run


def main() -> None:
    parser = argparse.ArgumentParser(description="Noir V0 desktop companion")
    parser.add_argument(
        "--simulate",
        action="store_true",
        help="use the in-process simulated transport",
    )
    args = parser.parse_args()
    run(simulated=args.simulate)


if __name__ == "__main__":
    main()
