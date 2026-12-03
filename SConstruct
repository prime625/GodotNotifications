#!/usr/bin/env python
import os
from SCons.Script import ARGUMENTS, Default, Glob, SConscript

env = SConscript("godot-cpp/SConstruct")
env.Append(CPPPATH=["src", "src/core", "src/platforms"])

sources = Glob("src/core/*.cpp")
sources += Glob("src/platforms/common/*.cpp")
sources += Glob("src/platforms/android/*.cpp")
sources += Glob("src/platforms/ios/*.mm")

if env["platform"] == "android":
    sources = Glob("src/core/*.cpp") + Glob("src/platforms/common/*.cpp") + Glob("src/platforms/android/*.cpp")
elif env["platform"] == "ios":
    sources = Glob("src/core/*.cpp") + Glob("src/platforms/common/*.cpp") + Glob("src/platforms/ios/*.mm")
else:
    sources = Glob("src/core/*.cpp") + Glob("src/platforms/common/*.cpp")

env.Append(CPPDEFINES=["NOTIFICATIONS_GDEXTENSION"])
target_dir = "addons/notifications/bin"
os.makedirs(target_dir, exist_ok=True)
target = target_dir + "/libgodot_notifications" + env["suffix"] + env["SHLIBSUFFIX"]
library = env.SharedLibrary(target=target, source=sources)
Default(library)