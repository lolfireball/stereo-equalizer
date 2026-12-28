#!/usr/bin/env python3
"""Builds Stereo Equalizer with the SDK's tools/build.py. Takes the same options, without the project folder.

The equalizer is a linear circuit solved in double precision, so no extra compiler settings are needed.
Use this project's build.py, not the SDK's, so the project folder is found the same way.
"""
import os
import sys

PROJECT = os.path.dirname(os.path.abspath(__file__))
SDK = os.path.abspath(os.environ.get("MPC_SDK") or os.path.join(PROJECT, "..", ".."))
if not os.path.isfile(os.path.join(SDK, "tools", "build.py")):
    sys.exit("MPC Plugin Builder SDK not found in %s.\n"
             "Set MPC_SDK to its folder, or put this project in the SDK's plugins/ folder. See README.md, Build." % SDK)
sys.path.insert(0, os.path.join(SDK, "tools"))
sys.path = [p for p in sys.path if os.path.abspath(p or ".") != PROJECT]   # "import build" must find the SDK's
import build  # noqa: E402

sys.exit(build.main([PROJECT] + sys.argv[1:]))
