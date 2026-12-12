"""Korean Windows front end for the Steam player installer."""

import argparse
import os
from pathlib import Path
import queue
import sys
import threading
import tkinter as tk
from tkinter import filedialog, messagebox, ttk

from player_game import STATE, discover
from player_install import perform


def supplies():
    return (
        (Path(sys.executable) if getattr(sys, "frozen", False) else Path(__file__))
        .resolve()
        .parent
    )


def explain(error):
    if isinstance(error, PermissionError):
        return (
            "선택한 게임 폴더에 파일을 쓸 수 없습니다. 게임과 모드 관리자를 닫아 주세요. 폴더 쓰기 권한이 필요한 경우 설치 파일을 관리자 권한으로 다시 실행하세요.\n\n"
            + str(error)
        )
    return str(error)


class Setup:
    def __init__(self, root, initial, *, portable=False):
        self.portable = portable
        self.root = root
        root.title("강지 오리진스 플러스 · 설치 및 복원")
        root.resizable(True, False)
        root.minsize(610, 285)
        self.events = queue.Queue()
        self.busy = False
        box = ttk.Frame(root, padding=(23, 18))
        box.pack(fill="both", expand=True)
        box.columnconfigure(0, weight=1)
        ttk.Label(
            box, text="강지 오리진스 플러스", font=("맑은 고딕", 17, "bold")
        ).grid(row=0, column=0, columnspan=2, sticky="w")
        ttk.Label(
            box, text="Windows Steam판  ·  " + ("본편 네 작품과 게임기어  ·  1.0.0 (v389)" if portable else "본편 네 작품과 게임기어  ·  1.0.0")
        ).grid(row=1, column=0, columnspan=2, sticky="w", pady=(2, 16))
        ttk.Label(box, text="Steam 게임 폴더").grid(row=2, column=0, sticky="w")
        self.path = tk.StringVar(value=str(initial) if initial else "")
        self.entry = ttk.Entry(box, textvariable=self.path, width=57)
        self.entry.grid(row=3, column=0, sticky="ew", pady=5)
        self.browse = ttk.Button(box, text="폴더 선택", command=self.choose)
        self.browse.grid(row=3, column=1, padx=(7, 0))
        self.message = tk.StringVar()
        ttk.Label(box, textvariable=self.message, wraplength=570).grid(
            row=4, column=0, columnspan=2, sticky="w", pady=(8, 4)
        )
        self.bar = ttk.Progressbar(box, mode="indeterminate")
        self.bar.grid(row=5, column=0, columnspan=2, sticky="ew", pady=(2, 10))
        actions = ttk.Frame(box)
        actions.grid(row=6, column=0, columnspan=2, sticky="e")
        ttk.Button(box, text="구성 요소 고지", command=self.notices).grid(
            row=7 if portable else 6,
            column=0,
            sticky="w",
            pady=(8, 0) if portable else 0,
        )
        self.apply = ttk.Button(
            actions,
            text="패치 설치" if portable else "설치",
            command=lambda: self.start("install"),
        )
        self.undo = ttk.Button(
            actions,
            text="원본 복원" if portable else "설치 전 상태로 복원",
            command=lambda: self.start("restore"),
        )
        self.buttons = [self.apply, self.undo]
        if portable:
            self.verify = ttk.Button(
                actions, text="파일 확인", command=lambda: self.start("verify")
            )
            self.launch = ttk.Button(
                actions, text="모드 실행", command=lambda: self.start("launch")
            )
            self.buttons = [self.apply, self.launch, self.verify, self.undo]
        for button in self.buttons:
            button.pack(side="left", padx=(6, 0))
        self.path.trace_add("write", lambda *_: self.idle_message())
        self.idle_message()
        root.protocol("WM_DELETE_WINDOW", self.close)
        root.after(120, self.poll)

    def idle_message(self, text=None):
        path = self.path.get().strip()
        installed = bool(path and (Path(path) / STATE).is_dir())
        self.apply.configure(state="disabled" if installed or not path else "normal")
        self.undo.configure(state="normal" if installed else "disabled")
        if self.portable:
            self.verify.configure(state="normal" if path else "disabled")
            self.launch.configure(state="normal" if installed else "disabled")
            if text is None and path:
                text = (
                    "[파일 확인]으로 v389 설치 여부를 확인하세요. 이전 판이면 [원본 복원] 후 [패치 설치]를 누르세요."
                    if installed
                    else "게임을 닫고 패치 설치를 누르세요. 같은 폴더의 patches.zip을 사용합니다."
                )
        self.message.set(
            text
            or (
                "설치 기록을 찾았습니다. 이 버튼으로 이전 상태를 복원할 수 있습니다."
                if installed
                else "게임을 닫고 설치를 누르세요. 패치와 읽기 도구를 자동으로 내려받습니다."
                if path
                else "Steam에서 관리 → 로컬 파일 보기를 열어 SonicOrigins 폴더를 선택하세요."
            )
        )

    def choose(self):
        folder = filedialog.askdirectory(
            parent=self.root, title="SonicOrigins 게임 폴더 선택", mustexist=True
        )
        if folder:
            self.path.set(folder)

    def notices(self):
        notice = (
            Path(getattr(sys, "_MEIPASS", Path(__file__).resolve().parent))
            / "runtime/NOTICE.txt"
        )
        if not notice.is_file():
            notice = Path(__file__).resolve().parents[1] / "NOTICE.md"
        w = tk.Toplevel(self.root)
        w.title("구성 요소 고지")
        body = tk.Text(w, wrap="word", width=78, height=26, padx=10, pady=8)
        bar = ttk.Scrollbar(w, command=body.yview)
        body.configure(yscrollcommand=bar.set)
        bar.pack(side="right", fill="y")
        body.pack(fill="both", expand=True)
        body.insert("1.0", notice.read_text(encoding="utf-8-sig"))
        body.configure(state="disabled")

    def start(self, action):
        if self.busy:
            return
        path = self.path.get().strip()
        if action == "restore" and not messagebox.askyesno(
            "강지 오리진스 복원",
            "이 설치기로 적용한 모드를 설치 전 상태로 되돌릴까요?",
            parent=self.root,
        ):
            return
        self.busy = True
        for w in (*self.buttons, self.browse, self.entry):
            w.configure(state="disabled")
        self.message.set("게임과 설치 기록을 확인하고 있습니다.")
        self.bar.start(45)

        def work():
            try:
                value = perform(
                    action,
                    path,
                    supplies(),
                    lambda text: self.events.put(("progress", text)),
                    portable=self.portable,
                )
                self.events.put(("done", value))
            except Exception as exc:
                self.events.put(("error", explain(exc)))

        threading.Thread(target=work, daemon=False).start()

    def poll(self):
        while not self.events.empty():
            kind, value = self.events.get_nowait()
            if kind == "progress":
                self.message.set(value)
                continue
            self.busy = False
            self.bar.stop()
            self.bar.configure(value=0)
            self.entry.configure(state="normal")
            self.browse.configure(state="normal")
            if kind == "done":
                self.idle_message(value)
                messagebox.showinfo("강지 오리진스", value, parent=self.root)
            else:
                self.idle_message()
                messagebox.showerror(
                    "작업을 완료할 수 없습니다", value, parent=self.root
                )
        self.root.after(120, self.poll)

    def close(self):
        if self.busy:
            messagebox.showinfo(
                "강지 오리진스",
                "현재 작업을 마치면 창을 닫을 수 있습니다.",
                parent=self.root,
            )
        else:
            self.root.destroy()


def main(*, portable=False):
    parser = argparse.ArgumentParser()
    parser.add_argument("--game", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--install", action="store_true")
    mode.add_argument("--restore", action="store_true")
    if portable:
        mode.add_argument("--verify", action="store_true")
    args = parser.parse_args()
    action = next(
        (
            name
            for name in ("install", "restore", "verify")
            if getattr(args, name, False)
        ),
        None,
    )
    if action:
        if not args.game:
            parser.error("--game is required")
        log = Path(os.environ["LOCALAPPDATA"]) / "GangziOrigins" / "last-install.log"
        log.parent.mkdir(parents=True, exist_ok=True)
        with log.open("w", encoding="utf-8", buffering=1) as f:

            def notify(msg):
                print(msg, file=f, flush=True)

            try:
                notify(
                    perform(
                        action,
                        args.game,
                        supplies(),
                        notify,
                        portable=portable,
                    )
                )
            except Exception as exc:
                import traceback

                traceback.print_exc(file=f)
                notify(explain(exc))
                return 1
        return 0
    root = tk.Tk()
    try:
        initial = args.game or discover()
    except OSError:
        initial = args.game
    Setup(root, initial, portable=portable)
    root.mainloop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
