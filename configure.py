# vim: set sts=2 ts=8 sw=2 tw=99 et:
"""
SteamTools - AMBuild configure script.

Supports SourceMod 1.12/1.13 and x86/x64 builds.
Pass --arch=x86 (default) or --arch=x64.

SteamTools is a pure SourceMod extension, so no Metamod:Source checkout is
required (or accepted).

Requires AMBuild 2.2.4 or later.
"""

import os
import sys

try:
    from ambuild2 import run
except:
    try:
        import ambuild
        sys.stderr.write('It looks like you have AMBuild 1 installed, but this project uses AMBuild 2.\n')
        sys.stderr.write('Upgrade to the latest version of AMBuild to continue.\n')
    except:
        sys.stderr.write('AMBuild must be installed to build this project.\n')
        sys.stderr.write('http://www.alliedmods.net/ambuild\n')
    sys.exit(1)

# Hack to show a decent upgrade message, which wasn't done until 2.2.
ambuild_version = getattr(run, 'CURRENT_API', '2.1')
if ambuild_version.startswith('2.1'):
    sys.stderr.write("AMBuild 2.2 or higher is required; please update\n")
    sys.exit(1)

# The source path is the directory containing this script (the repository
# root), which holds AMBuildScript / Extension/AMBuilder / buildbot.
source_path = os.path.dirname(os.path.abspath(__file__))

builder = run.BuildParser(sourcePath=source_path, api='2.2')
builder.options.add_argument('--sm-path', type=str, dest='sm_path', default=None,
                              help='Path to the SourceMod source tree')
builder.options.add_argument('--steamworks-path', type=str, dest='steamworks_path', default=None,
                              help='Path to the Steamworks SDK')
builder.options.add_argument('--enable-debug', action='store_const', const='1', dest='debug',
                              help='Enable debugging symbols')
builder.options.add_argument('--enable-optimize', action='store_const', const='1', dest='opt',
                              help='Enable optimization')
builder.options.add_argument('--target', default=None,
                              help='Override the default build target')
builder.options.add_argument('--version', type=str, dest='version', default=None,
                              help='Override the version string baked into the binary')
builder.options.add_argument('--arch', default='x86', dest='arch',
                              choices=['x86', 'x64'],
                              help='Target architecture (default: %default)')
builder.Configure()
