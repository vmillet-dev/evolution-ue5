"""Runs one of these files in a Blender without interface, with the same NAME=value arguments as mcp_run.py:

blender --background --python headless.py -- scene_shore.py OUT=image.png LIGHT=gold
"""

import json
import os
import sys

args = sys.argv[sys.argv.index("--") + 1 :]
here = os.path.dirname(os.path.abspath(__file__))
path = args[0] if os.path.isabs(args[0]) else os.path.join(here, args[0])


def read_value(text):
    try:
        return json.loads(text)
    except ValueError:
        return text


values = dict(HERE=here, **{k: read_value(v) for k, v in (a.split("=", 1) for a in args[1:])})
with open(path, encoding="utf-8") as source:
    exec(compile(source.read(), path, "exec"), values)
print("RESULT", json.dumps(values.get("result"), ensure_ascii=False, default=repr))
