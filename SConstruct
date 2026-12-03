#!/usr/bin/env python

import os
import sys

from SCons.Script import (
    Environment,
    Default,
    Glob,
    SConscript
)

# Verify godot-cpp exists.
if not os.path.isfile("godot-cpp/SConstruct"):
    print("ERROR: godot-cpp/SConstruct was not found!")
    print("Current directory:", os.getcwd())
    print("Directory contents:", os.listdir("."))
    sys.exit(1)

# Create build environment.
local_env = Environment()
env = local_env.Clone()

# Load godot-cpp bindings.
env = SConscript(
    "godot-cpp/SConstruct",
    {
        "env": env,
        "api_version": "4.7"
    }
)

# Include directories.
env.Append(
    CPPPATH=[
        "src",
        "src/core",
        "src/platforms",
        "src/platforms/android"
    ]
)

# Collect shared sources.
sources = Glob("src/core/*.cpp")
sources += Glob("src/platforms/common/*.cpp")

if env["platform"] == "android":
    sources += Glob("src/platforms/android/*.cpp")

elif env["platform"] == "ios":
    sources += Glob("src/platforms/ios/*.mm")

# Output directory.
target_dir = "addons/notifications/bin"
os.makedirs(target_dir, exist_ok=True)

target = (
    target_dir
    + "/libgodot_notifications"
    + env["suffix"]
    + env["SHLIBSUFFIX"]
)

library = env.SharedLibrary(
    target=target,
    source=sources
)

Default(library)