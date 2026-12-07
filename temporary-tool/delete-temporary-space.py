"""Delete one owned ILS temporary space by id and confirm actual removal."""
import argparse
import json
import sys

sys.dont_write_bytecode = True
from temporary_spaces import SpaceError, TemporarySpaces


class Parser(argparse.ArgumentParser):
    def error(self, message):
        raise SpaceError("INVALID_ARGUMENT", message)


def main():
    try:
        parser = Parser(description=__doc__)
        parser.add_argument("--id", required=True)
        args = parser.parse_args()
        result = TemporarySpaces().delete(args.id)
    except SpaceError as error:
        result = error.result()
    except OSError as error:
        result = {"ok": False, "error": {"code": "IO_ERROR", "message": str(error)}}
    print(json.dumps(result, ensure_ascii=True))
    return 0 if result["ok"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
