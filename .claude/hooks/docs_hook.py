# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Claude Code hooks for the documentation, around scripts/check-docs.py.

  docs_hook.py edited   PostToolUse (Edit|Write): checks the page just written and
                        reminds of its translation; exit 2 shows the report to Claude.
  docs_hook.py stop     Stop: refuses to stop while a changed page lacks its
                        translation or breaks a link.
  docs_hook.py commit   PreToolUse (git commit): blocks the commit while the whole
                        documentation does not pass.
"""
import json
import os
import re
import subprocess
import sys

ROOT = os.environ.get("CLAUDE_PROJECT_DIR") or os.path.normpath(
    os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
CHECK = os.path.join(ROOT, "scripts", "check-docs.py")


def is_doc(path):
    rel = os.path.relpath(os.path.abspath(path), ROOT)
    return rel.endswith(".md") and (rel.startswith("docs" + os.sep) or rel.startswith(".claude" + os.sep)
                                    or rel in ("README.md", "README.fr.md", "AGENTS.md"))


def run(*args):
    result = subprocess.run([sys.executable, "-I", CHECK, *args], cwd=ROOT, capture_output=True,
                            text=True)
    return result.returncode, result.stdout.strip()


def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else ""
    try:
        event = json.load(sys.stdin)
    except ValueError:
        event = {}
    if mode == "edited":
        path = (event.get("tool_input") or {}).get("file_path", "")
        if not path or not is_doc(path):
            return 0
        code, report = run(path)
        if code:
            print("Documentation check of " + os.path.relpath(path, ROOT) + " (expected while the "
                  "translation is in progress; resolve before finishing):\n" + report, file=sys.stderr)
            return 2
        return 0
    if mode == "stop":
        if event.get("stop_hook_active"):
            return 0
        code, report = run("--changed")
        if code:
            print("The documentation changed in this turn does not pass scripts/check-docs.py. "
                  "Update the translation or fix the links, or say why it must wait:\n" + report,
                  file=sys.stderr)
            return 2
        return 0
    if mode == "commit":
        # The settings filter on "git commit" is best-effort: check the command here too.
        command = (event.get("tool_input") or {}).get("command", "")
        if not re.search(r"(^|[;&|(]\s*)(rtk\s+)?git\s+(-C\s+\S+\s+)?commit\b", command):
            return 0
        code, report = run()
        if code:
            print("Commit blocked: scripts/check-docs.py reports problems in the documentation:\n"
                  + report, file=sys.stderr)
            return 2
        return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
