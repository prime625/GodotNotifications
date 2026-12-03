#!/usr/bin/env python

import os
import sys

from SCons.Script import Environment, Default, Glob, SConscript

if not os.path.isfile("godot-cpp/SConstruct"):
    print("ERROR: godot-cpp/SConstruct was not found!")
    print("Current directory:", os.getcwd())
    print("Directory contents:", os.listdir("."))
    sys.exit(1)

local_env = Environment()
env = local_env.Clone()

env = SConscript(
    "godot-cpp/SConstruct",
    {
        "env": env,
        "api_version": "4.7"
    }
)

env.Append(
    CPPPATH=[
        "src",
        "src/core",
        "src/platforms",
        "src/platforms/android"
    ]
)

sources = Glob("src/core/*.cpp")

if env["platform"] == "android":
    sources += Glob("src/platforms/android/*.cpp")
elif env["platform"] == "ios":
    sources += Glob("src/platforms/ios/*.mm")

if env["platform"] == "android":
    abi = {"x86_32": "x86"}.get(env["arch"], env["arch"])
    target_dir = os.path.join("addons", "notifications", "bin", "android", abi)
    os.makedirs(target_dir, exist_ok=True)
    target = os.path.join(target_dir, "libgodot_notifications.so")
else:
    target_dir = os.path.join("addons", "notifications", "bin")
    os.makedirs(target_dir, exist_ok=True)
    target = (
        target_dir
        + "/libgodot_notifications"
        + env["suffix"]
        + env["SHLIBSUFFIX"]
    )

library = env.SharedLibrary(target=target, source=sources)
Default(library)
