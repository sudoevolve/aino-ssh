"""启动独立诊断实例，读取调试快照；仅结束本脚本创建的进程。"""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import verify_render as vr


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--secs", type=float, default=8)
    parser.add_argument("--env", default="", help="逗号分隔的 K=V")
    parser.add_argument("--state", type=Path, default=ROOT / "build/gui_state.txt")
    parser.add_argument("--shot", type=Path)
    args = parser.parse_args()
    args.state.parent.mkdir(parents=True, exist_ok=True)
    args.state.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(prefix="aino-ssh-gui-") as home:
        env = dict(os.environ, AINO_SSH_HOME=home, AINO_SSH_DEBUG_FILE=str(args.state.resolve()))
        for item in filter(None, args.env.split(",")):
            key, separator, value = item.partition("=")
            if not separator:
                parser.error("--env 必须为 K=V")
            env[key.strip()] = value
        process = subprocess.Popen([str(ROOT / "build/Release/aino_ssh.exe")], env=env,
                                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            time.sleep(args.secs)
            print(f"alive={process.poll() is None}")
            if args.state.exists():
                print(args.state.read_text(encoding="utf-8"))
            if args.shot:
                from PIL import Image
                window = vr.find_window_by_pid(process.pid)
                if not window:
                    raise RuntimeError("未找到诊断实例窗口")
                raw, width, height, *_ = vr.grab_raw(window)
                args.shot.parent.mkdir(parents=True, exist_ok=True)
                Image.frombuffer("RGB", (width, height), raw, "raw", "BGRX", 0, 1).save(args.shot)
        finally:
            if process.poll() is None:
                process.terminate()
            process.wait(timeout=5)


if __name__ == "__main__":
    main()
