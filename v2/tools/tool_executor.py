#!/usr/bin/env python3
import signal
import threading
from argparse import Namespace
from concurrent.futures import ThreadPoolExecutor, as_completed
from datetime import datetime
import sys
from pathlib import Path
from typing import Callable
from enum import Enum

import globals
from globals import Icons

if __name__ == "__main__":
    print("ERROR: Do not call tool_executor from the command line! It is meant to be invoked from other scripts!")
    sys.exit(1)

# Assume whoever is using this initialized colorama
from colorama import Fore
from colorama import Style

class Logger:
    def __init__(self, source_path, icons: Icons):
        # Set up error logging
        self.log_dir = source_path / "Logs"
        self.log_dir.mkdir(exist_ok=True)
        self.log_file = self.log_dir / f"build_errors_{datetime.now().strftime('%Y%m%d_%H%M%S')}.log"
        self.log_lock = threading.Lock()
        self.error_count = 0
        self.interrupted = False
        self.icons = icons

        # Register interrupt handler
        signal.signal(signal.SIGINT, self.HandleInterrupt)

    def LogError(self, message):
        self.error_count += 1
        with self.log_lock:
            with open(self.log_file, 'a', encoding='utf-8') as f:
                f.write(f"[{datetime.now().strftime('%Y-%m-%d %H:%M:%S')}] {message}\n")

    def HandleInterrupt(self, signum, frame):
        self.interrupted = True
        with self.log_lock:
            with open(self.log_file, 'a', encoding='utf-8') as f:
                f.write(f"\n[{datetime.now().strftime('%Y-%m-%d %H:%M:%S')}] Build interrupted by user (Ctrl+C)\n")
        print(f"\n\n{Fore.RED}{self.icons.WARN()} Build interrupted! Log file saved to: {Style.RESET_ALL}{self.log_file}")
        sys.exit(1)

class ExecutionStatus(Enum):
    NONE = 0
    COMPRESSING = 1
    COMPILING = 2
    COPYING = 3
    COMPLETED = 4
    SKIPPED = 5
    FAILED = 6

# Execute some function on a list of files
class ToolExecutor:
    def __init__(self, file_list: list[Path], icons: Icons | None = None, logger: Logger | None = None,
                 num_jobs = 8, is_ci_mode = False):
        self.last_display_lines = 0
        self.completed = 0       # Files completed with a successful result
        self.failed = 0          # Files completed with a failed result
        self.skipped = 0         # Files skipped
        self.files_processed = 0 # Files completed with any result
        self.active_files: list[str] = []
        self.total_files = len(file_list)
        self.file_list: list[Path] = file_list
        self.active_lock = threading.Lock()
        self.is_ci_mode = is_ci_mode
        self.num_jobs = num_jobs
        self.logger = logger
        self.icons = icons if icons else Icons(is_ci_mode)

    def ClearDisplay(self):
        if self.is_ci_mode:
            return
        for _ in range(self.last_display_lines):
            print("\r\033[K\033[A", end="")
        print("\r\033[K", end="")

    def UpdateDisplay(self):
        """Update the progress display"""
        lines = []

        # Show active files (up to 3)
        if self.active_files:
            lines.append("Currently processing:")
            for i, f in enumerate(self.active_files[:3]):
                lines.append(f"  {self.icons.BULLET()} {f}")
            if len(self.active_files) > 3:
                lines.append(f"  ... and {len(self.active_files) - 3} more")
            lines.append("")

        # Show progress bar
        progress = self.completed / self.total_files if self.total_files > 0 else 0
        bar_width = 50
        filled = int(bar_width * progress)
        bar = self.icons.BAR_FULL() * filled + self.icons.BAR_EMPTY() * (bar_width - filled)
        lines.append(f"[{bar}] {self.completed}/{self.total_files} ({progress * 100:.1f}%)")

        # Print all lines
        for line in lines:
            print(line)

        self.last_display_lines = len(lines)

    def ProgressCallback(self, filename, status: ExecutionStatus):
        with self.active_lock:
            if status in [ExecutionStatus.COPYING, ExecutionStatus.COMPILING, ExecutionStatus.COMPRESSING]:
                self.active_files.append(filename)
            elif status is not ExecutionStatus.NONE:
                self.files_processed += 1
                match status:
                    case ExecutionStatus.COMPLETED:
                        self.completed += 1
                    case ExecutionStatus.FAILED:
                        self.failed += 1
                    case ExecutionStatus.SKIPPED:
                        self.skipped += 1
                if filename in self.active_files:
                    self.active_files.remove(filename)

            self.ClearDisplay()
            self.UpdateDisplay()

    def Execute(self,
                handler: Callable[[Path, Path, Path, Namespace, Callable[[str, ExecutionStatus], None] | None, Logger | None], bool],
                source_path: Path, destination_path: Path, args: Namespace,
                progress_callback: Callable[[str, ExecutionStatus], None] | None,
                logger: Logger | None):
        print(f"Processing files using {self.num_jobs} parallel jobs")
        print(f"Total files: {self.total_files}\n")

        # Process files in parallel using threads
        with ThreadPoolExecutor(max_workers=self.num_jobs) as executor:
            # Submit all jobs
            future_to_file = {
                executor.submit(handler, file_path, source_path, destination_path, args,
                                progress_callback if progress_callback else self.ProgressCallback,
                                logger): file_path
                for file_path in self.file_list
            }

            # Process completed jobs
            for future in as_completed(future_to_file):
                file_path = future_to_file[future]
                try:
                    future.result()
                except Exception as e:
                    if logger:
                        logger.LogError(f"Unhandled exception processing {file_path.name}: {str(e)}")
                    with self.active_lock:
                        self.ClearDisplay()
                        print(
                            f"{Fore.RED}Error processing {file_path.name} {Style.RESET_ALL}(logged to {logger.log_file.name})")
                    self.UpdateDisplay()

            # Clear the final progress display
            with self.active_lock:
                self.ClearDisplay()
                print(
                    f"{Fore.BLUE}{self.icons.CHECK()} Processed: {self.files_processed}/{self.total_files} total files {Style.RESET_ALL}\n"
                    f"{Fore.GREEN}{self.icons.CHECK()} Completed: {self.completed}/{self.files_processed} files processed {Style.RESET_ALL}\n"
                    f"{Fore.RED}{self.icons.CHECK()} Failed:    {self.failed}/{self.files_processed} files processed {Style.RESET_ALL}\n"
                    f"{Fore.WHITE}{self.icons.CHECK()} Skipped:   {self.skipped}/{self.files_processed} files processed {Style.RESET_ALL}\n")
                if logger and logger.error_count > 0:
                    print(
                        f"{Fore.RED}{self.icons.WARN()} {logger.error_count} error(s) occurred. Check log file: {Style.RESET_ALL}{logger.log_file}")
                print()