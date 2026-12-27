"""Sends a Python file to the running Blender through the Blender Lab MCP server (tool execute_blender_code).

    python mcp_run.py build.py [NAME=value ...]

NAME=value pairs become Python variables at the top of the file (values are read as JSON when they can be, as text otherwise).
Run it with a Python that has the `mcp` package (the one of the blender-mcp tool does). BLENDER_MCP names the server's command.
"""

import asyncio
import json
import os
import sys
import time

from mcp import ClientSession, StdioServerParameters
from mcp.client.stdio import stdio_client

SERVER = os.environ.get("BLENDER_MCP", "blender-mcp")


def read_value(text):
    try:
        return json.loads(text)
    except ValueError:
        return text


async def run(code):
    with open(os.devnull, "w") as quiet:
        async with stdio_client(StdioServerParameters(command=SERVER), errlog=quiet) as (read, write):
            async with ClientSession(read, write) as session:
                await session.initialize()
                return await session.call_tool("execute_blender_code", {"code": code})


def main():
    path = os.path.abspath(sys.argv[1])
    lines = ["HERE = {!r}".format(os.path.dirname(path))]
    lines += ["{} = {!r}".format(*[f(p) for f, p in zip((str, read_value), arg.split("=", 1))]) for arg in sys.argv[2:]]
    with open(path, encoding="utf-8") as source:
        code = "\n".join(lines) + "\n" + source.read()
    start = time.time()
    answer = asyncio.run(run(code))
    text = answer.content[0].text if answer.content else ""
    try:
        data = json.loads(text)
    except ValueError:
        data = {"status": "error", "message": text}
    if data.get("stdout"):
        print(data["stdout"].rstrip())
    if data.get("status") != "ok":
        print(data.get("message", text), data.get("stderr", ""), file=sys.stderr)
        return 1
    print(json.dumps(data.get("result"), ensure_ascii=False), "({:.1f} s)".format(time.time() - start))
    return 0


if __name__ == "__main__":
    sys.exit(main())
