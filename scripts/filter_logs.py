#!/usr/bin/env python3

import re
import argparse
from dataclasses import dataclass

################################################################################
# !! IMPORTANT, README !!
# 
# Add new pattern definitions to PATTERNS, then add the relevant post-processing
# logic to `post_process_logs`, and write to `entry.pretty_line`. The rest of
# the script will take care of parsing, filtering and formatting the logs.
#
################################################################################

@dataclass
class Pattern:
   arity: int
   """ Number of arguments in your pattern """
   
   description: str
   """
   Description of the pattern to match. MUST conform to PatternName(Arg1, ...).
   If your pattern takes in zero arguments, then write PatternName().
   """

   pattern_fmt: str
   """
   The regex string to match your pattern. Use Python format string {i} to match
   the ith argument (!! this is 0-indexed !!). DO NOT use capturing groups in
   your pattern, otherwise things will be messy! Keep in mind your pattern args
   might be a regular expression too (i.e., .*).
   """

   def name(self) -> str:
      """ Extract the pattern name from the description """
      return self.description.partition('(')[0]

PATTERNS: list[Pattern] = [
   Pattern(2, 'Send(from_tid, to_tid)', r'::Send: \["[^"]*", {0}\]: Tid = {1},'),
   Pattern(1, 'Receive(my_tid)', r'::Receive: \["[^"]*", {0}\]'),
   Pattern(2, 'Reply(my_tid, to_tid)', r'::Reply: \["[^"]*", {0}\]: Tid = {1},'),
]

################################################################################
# Post-processing logs
################################################################################

RE_MAILBOX_PARSE = re.compile(r'::receive_one_mailbox: \["[^"]*", (\d+)')

@dataclass
class AppState:
   lines: list[str]
   args: argparse.Namespace
   procs: dict[int, tuple[str, int]] # tid -> (name, prio)
   rpc: dict[str, str] # hex hash -> rpc name

@dataclass
class LogData:
   pat: Pattern
   matches: tuple[str, ...]
   idx: int
   line: str
   hexdump: list[str]
   pretty_line: str | None = None

def post_process_logs(entry: LogData, app: AppState):
   pattern_name = entry.pat.name()
   if app.args.show_all:
      pretty_name = purple(f'[{pattern_name}]')
   else:
      pretty_name = purple(f'[{pattern_name}]'.ljust(10))
   try:
      if pattern_name == 'Send':
         payload = parse_hexdump(entry.hexdump)
         rpc_hex = ''.join(reversed(payload[0:8]))
         rpc_name = blue(app.rpc.get(rpc_hex, rpc_hex))
         tid_from = int(entry.matches[0])
         proc_from = app.procs.get(tid_from, '?')[0]
         tid_to = int(entry.matches[1])
         proc_to = app.procs.get(tid_to, '?')[0]
         entry.pretty_line = f'{pretty_name} {rpc_name} from {purple(tid_from)} -> {purple(tid_to)} ({proc_from} -> {proc_to})'
      elif pattern_name == 'Receive':
         mailbox_line = app.lines[entry.idx+1]
         mailbox_match = RE_MAILBOX_PARSE.search(mailbox_line)
         tid_from = int(entry.matches[0])
         proc_from = app.procs.get(tid_from, '?')[0]
         if mailbox_match:
            tid_to = int(mailbox_match.groups()[0])
            proc_to = app.procs.get(tid_to, '?')[0]
            entry.pretty_line = f'{pretty_name} by {purple(tid_from)} <- {purple(tid_to)} ({proc_from} <- {proc_to})'
         else:
            entry.pretty_line = f'{pretty_name} by {purple(tid_from)} ({proc_from})'
      elif pattern_name == 'Reply':
         tid_from = int(entry.matches[0])
         proc_from = app.procs.get(tid_from, '?')[0]
         tid_to = int(entry.matches[1])
         proc_to = app.procs.get(tid_to, '?')[0]
         entry.pretty_line = f'{pretty_name} from {purple(tid_from)} -> {purple(tid_to)} ({proc_from} -> {proc_to})'
      else:
         raise ValueError()
   except Exception:
      entry.pretty_line = None

################################################################################
# Internal log parsing functions
################################################################################

RE_HEXDUMP = re.compile(r'hexdump: ')
RE_HEXDUMP_PARSE = re.compile(r'hexdump: ([^\|]*)\|')
RE_PROCESS = re.compile(r'core::thread::Thread::add_to_scheduler: \["([^"]*)", (\d+)')
RE_RPC = re.compile(r'Registering handler for function ([^#]*) # ([0-9A-Fa-f]+)')
RE_ANSI_ESCAPE = re.compile(br'''
   (?: # either 7-bit C1, two bytes, ESC Fe (omitting CSI)
      \x1B
      [@-Z\\-_]
   |   # or a single 8-bit byte Fe (omitting CSI)
      [\x80-\x9A\x9C-\x9F]
   |   # or CSI + control codes
      (?: # 7-bit CSI, ESC [ 
         \x1B\[
      |   # 8-bit CSI, 9B
         \x9B
      )
      [0-?]*  # Parameter bytes
      [ -/]*  # Intermediate bytes
      [@-~]   # Final byte
   )
''', re.VERBOSE)

@dataclass
class PeriodicLogData:
   logs: list[LogData]
   repeats: int

def error(x: str):
   print(f"\x1b[0;31m{x}\x1b[0m")
   exit(-1)

def warn(x: str):
   print(f"\x1b[0;33mUh-oh: {x}\x1b[0m")

def green(x: str):
   return f"\x1b[1;32m{x}\x1b[0m"

def blue(x):
   return f"\x1b[0;34m{x}\x1b[0m"

def purple(x):
   return f"\x1b[1;35m{x}\x1b[0m"

def parse_function_call(s) -> tuple[str,...]:
   # Written by Claude to parse Function(Arg1, ...)
   s = re.sub(r'\s+', '', s)
   match = re.match(r'([a-zA-Z_][a-zA-Z0-9_]*)\((.*)\)', s)
   if not match:
      raise ValueError(f"Invalid function call format: {s}")
   fn_name, args_str = match.groups()
   if not args_str:
      return (fn_name,)
   args = args_str.split(',')
   return (fn_name, *args)

def get_pattern_help_text() -> str:
   text = \
      "This will process all log entries matching the specified pattern.\n" \
      "This option can be repeated. i.e., -m PATTERN1 -m PATTERN2 ...\n" \
      "Each PATTERN is of the following syntax:\n" \
      "    name(arg1, arg2, ...)\n"\
      "Where \"name\" is the name of the pattern, and each \"arg_i\" is a\n" \
      "regular expression to match that parameter. We will now document\n" \
      "all the available patterns below:\n"
   for pat in PATTERNS:
      text += f"    {pat.description}\n"
   text +=\
      "For example:\n"\
      "    -m 'Send(.*, 3)' will match all Send() syscalls from any TID\n"\
      "                     to the process with TID=3\n"
   return text

def build_pattern(m: str):
   fn = parse_function_call(m)
   args = (f'({x})' for x in fn[1:])
   fn_name = fn[0] if len(fn) > 0 else ""
   for PAT in PATTERNS:
      name = PAT.name()
      if name != fn_name:
         continue
      if len(fn) != PAT.arity + 1:
         raise ValueError(f"Expected pattern: {PAT.description}")
      return (PAT, re.compile(PAT.pattern_fmt.format(*args)))
   raise ValueError(f"Invalid function specified: {m}")

def parse_hexdump(lines: list[str]):
   result: list[str] = []
   for line in lines:
      m = RE_HEXDUMP_PARSE.search(line)
      if not m:
         return []
      result += m.groups()[0].strip().split(' ')
   return result

def find_repeating_pattern(logs: list[LogData]):
   """
   Handwritten function to find any sufficiently large periodic sections of
   the input log. Returns a processed version of the input log list.
   """
   output_logs: list[LogData | PeriodicLogData] = []
   lines: list[str] = [ x.pretty_line or x.line for x in logs ]
   occurs: dict[str, list[int]] = dict()
   N = len(lines)
   # Build map of line text -> [each index the line occurs at]
   for i, line in enumerate(lines):
      occurs.setdefault(line, []).append(i)
   # For each line with multiple occurrences, check periodicity
   i = 0
   while i < N:
      # Grab all the line's occurrences past this index
      indicies = [ x for x in occurs[lines[i]] if x >= i ]
      M = len(indicies)
      # Let's say periodicity requires at least 20 lines to be worthwhile
      if M < 2 or M >= 2 and (M * (indicies[1]-indicies[0]) < 20):
         indicies = []
      # Test all possible period lengths if we're starting at i
      period = 1
      period_repeats = 1
      for j in indicies[1:]:
         proposed_period = j-indicies[0]
         # Gather the occurrence indices of all the lines in this period
         arr = []
         for k in range(proposed_period):
            arr += occurs[lines[i+k]]
         arr = sorted(x for x in arr if x >= i)
         # Find max index such that the repetition fails
         max_repeats_index = len(arr)
         for k in range(len(arr)):
            if arr[k] != arr[0] + k:
               max_repeats_index = k
               break
         # This index must survive at least 2 periodic repeats
         if max_repeats_index < proposed_period * 2:
            continue
         # From this index, deduce the number of repeats of our period. We
         # have therefore found our period now.
         period = proposed_period
         period_repeats = max_repeats_index // proposed_period
         break
      # Build the output_logs list
      if period_repeats == 1:
         output_logs.append(logs[i])
      else:
         output_logs.append(PeriodicLogData(logs[i:i+period], period_repeats))
      # Increase the index by the periodic section we found (or didn't find)
      i += period * period_repeats
   return output_logs

################################################################################
# Passes to summarize the logs
################################################################################

def get_all_processes(lines: list[str]) -> dict[int, tuple[str, int]]:
   processes: dict[int, str] = dict()
   for line in lines:
      m = RE_PROCESS.search(line)
      if not m: continue
      processes[int(m.groups()[1])] = (m.groups()[0], -1)
   return processes

def get_all_rpc(lines: list[str]) -> dict[str, str]:
   rpcs: dict[str, str] = dict()
   for line in lines:
      m = RE_RPC.search(line)
      if not m: continue
      name = m.groups()[0]
      # TODO: Filter name
      rpcs[m.groups()[1]] = name
   return rpcs

def print_log(entry: LogData, app: AppState, indent = False):
   top = green('┏')
   mid = green('┃')
   bot = green('┗')
   emp = green(' ')
   print(mid if indent else top if app.args.show_all else emp, end=' ')
   if entry.pretty_line:
      print(entry.pretty_line)
   elif not app.args.show_all:
      print(entry.line)
   else:
      print(purple("?"))
   if app.args.show_all:
      details = [entry.line] + entry.hexdump
      N = len(details)
      for i, x in enumerate(details):
         print(bot if i == N-1 and not indent else mid, x)

################################################################################
# Main function
################################################################################

def main():
   parser = argparse.ArgumentParser(
      description=\
         "Program to parse through kernel log messages. It will post-process the logs\n"
         "given several patterns to match (see help text for \"-m\"). If run without any\n"
         "patterns, this will instead output a short summary of the log file.",
      formatter_class=argparse.RawTextHelpFormatter
   )
   parser.add_argument("file_path", help="Path to the input file")
   parser.add_argument("-m", metavar="PATTERN", action="append", default=[], help=get_pattern_help_text())
   parser.add_argument("-v", "--show-all", action="store_true", help= \
                       "Enable verbose mode. This will dump the raw logs in between the\n"
                       "processed log entried (which will be in color).")
   parser.add_argument("-s", "--show-summary", action="store_true", help= \
                       "Show the summary of the log file before the log contents.")
   parser.add_argument("--unroll", action="store_true", help= \
                       "Unrolls the log entirely. Disable sectioning logs as periodic.")
   args = parser.parse_args()
   lines: list[str] = []
   
   # 1. Grab all the lines of the file
   try:
      with open(args.file_path, 'rb') as fp:
         result = RE_ANSI_ESCAPE.sub(b'', fp.read())
         result_decode = result.decode('ascii', errors='ignore')
         lines = result_decode.splitlines(False)
   except FileNotFoundError:
      error(f"Error: File '{args.file_path}' does not exist.")
   except Exception as e:
      error(f"Error: {e}")

   # 2. Build a repository of patterns to match from the specifier
   patterns: list[tuple[Pattern, re.Pattern[str]]] = []
   try:
      patterns = [build_pattern(m) for m in args.m]
   except ValueError as e:
      error(f"Error trying to parse patterns! {e}")
   
   # 3. Data mine the log file for metadata
   app = AppState(lines, args, get_all_processes(lines), get_all_rpc(lines))
   
   # 4. Run the pattern matcher on the log
   logs: list[LogData] = []
   state = 'INITIAL'
   for i, line in enumerate(lines):
      if state in ['FOUND', 'HEXDUMP']:
         if RE_HEXDUMP.search(line):
            state = 'HEXDUMP'
         else:
            state = 'INITIAL'
      else:
         for pat, repat in patterns:
            m = repat.search(line)
            if m:
               logs.append(LogData(pat, m.groups(), i, line.strip(), []))
               state = 'FOUND'
               break
         else:
            state = 'INITIAL'
      if state == 'HEXDUMP' and len(logs) > 0:
         logs[-1].hexdump.append(line.strip())
   for entry in logs:
      post_process_logs(entry, app)
   
   # 5. Dump it as structured output
   show_summary = args.show_summary or len(args.m) == 0
   if show_summary:
      print(blue("Dumping all the processes now:"))
      for tid, v in sorted([ (k, v) for k, v in app.procs.items() ], key=lambda x: x[0]):
         print(f"  ({str(tid).rjust(3)}) {v[0]}")
      print()
      print(blue("Dumping all RPC functions now:"))
      for k, v in app.rpc.items():
         print(f"  {k}: {v}")
      print()
   if len(args.m) > 0:
      print(blue("Dumping the logs now:"))
      periodic_log = logs if args.unroll else find_repeating_pattern(logs)
      for entry in periodic_log:
         if isinstance(entry, PeriodicLogData):
            print(green(f"<section repeats={entry.repeats}>"))
            for x in entry.logs:
               print_log(x, app, True)
            print(green(f"</section>"))
         else:
            print_log(entry, app)
      if len(logs) == 0:
         print("  There are no logs that matches the given pattern(s).")

if __name__ == "__main__":
   main()
