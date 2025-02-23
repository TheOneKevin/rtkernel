import re

def parse_log(log_text):
    """
    Parse the log string and return records for each line:
    [
      {
       'line': line number,
       'client': client id (int),
       'tid': TID (int),
       'iteration': current iteration count i (int),
       'total_iter': total iteration count n (int),
       'delay': delay d (int),
       'cumulative': cumulative delay i*d (int)
      },
      ...
    ]
    Expected log format:
      Client #<client> TID=<tid> Iteration <i>/<n> Delay=<d>
    """
    pattern = re.compile(r"Client\s+#(\d+)\s+TID=(\d+)\s+Iteration\s+(\d+)/(\d+)\s+Delay=(\d+)")
    lines = log_text.strip().splitlines()
    events = []
    for idx, line in enumerate(lines, start=1):
        match = pattern.search(line)
        if match:
            client = int(match.group(1))
            tid = int(match.group(2))
            iteration = int(match.group(3))
            total_iter = int(match.group(4))
            delay = int(match.group(5))
            cumulative = iteration * delay
            events.append(
                {
                    "line": idx,
                    "client": client,
                    "tid": tid,
                    "iteration": iteration,
                    "total_iter": total_iter,
                    "delay": delay,
                    "cumulative": cumulative,
                }
            )
        else:
            print(f"[Warning] Unable to parse line {idx}: {line}")
    return events


def check_global_order(events):
    """
    Check if the global order meets the requirement that cumulative delay should not decrease.
    If the cumulative delay of a line is smaller than the previously seen maximum cumulative delay, record it as an issue.
    Return a list of problematic line numbers.
    """
    max_cum = -1
    error_lines = []
    for e in events:
        if e["cumulative"] < max_cum:
            error_lines.append(e["line"])
        else:
            max_cum = e["cumulative"]
    return error_lines


def build_table(events, client_list):
    """
    Based on the parsed events and the specified client list (e.g., [1,2,3,4]),
    build a table with "number of rows = len(events)", each row corresponding to a log record in order,
    and each column corresponding to a client id.

    Return: table, where
    table[r] = { 1: 'i(cum)', 2: '', 3: '', 4: '' }  # example
    If a row is for client id=2, fill "i(cum)" in key 2, leave other columns empty.
    """
    table = []
    # Create an empty row for each event with keys from client_list
    for _ in range(len(events)):
        row_dict = {client: "" for client in client_list}
        table.append(row_dict)

    for row_index, e in enumerate(events):
        client = e["client"]
        i = e["iteration"]
        c = e["cumulative"]
        # Only fill if the client is in our client_list
        if client in client_list:
            table[row_index][client] = f"{i}({c})"

    return table


def print_table(table, client_list):
    """
    Print the constructed table in multiple columns.
    For example:

         Client #1   Client #2   Client #3   Client #4
      1    1(10)
      2    2(20)
      3             1(23)
      4    3(30)
      ...
    """
    # Print header with client ids
    header_str = "     " + "".join(f"{'Client #'+str(client):>12}" for client in client_list)
    print(header_str)
    print("-" * len(header_str))

    # Print each row with its line number
    for r, row_dict in enumerate(table, start=1):
        row_str = f"{r:>4} "
        for client in client_list:
            row_str += f"{row_dict[client]:>12}"
        print(row_str)


if __name__ == "__main__":
    log_text = """
Client #1 TID=3 Iteration 1/20 Delay=10
Client #1 TID=3 Iteration 2/20 Delay=10
Client #2 TID=5 Iteration 1/9 Delay=23
Client #1 TID=3 Iteration 3/20 Delay=10
Client #3 TID=6 Iteration 1/6 Delay=33
Client #1 TID=3 Iteration 4/20 Delay=10
Client #2 TID=5 Iteration 2/9 Delay=23
Client #1 TID=3 Iteration 5/20 Delay=10
Client #1 TID=3 Iteration 6/20 Delay=10
Client #3 TID=6 Iteration 2/6 Delay=33
Client #2 TID=5 Iteration 3/9 Delay=23
Client #4 TID=7 Iteration 1/3 Delay=71
Client #1 TID=3 Iteration 7/20 Delay=10
Client #1 TID=3 Iteration 8/20 Delay=10
Client #1 TID=3 Iteration 9/20 Delay=10
Client #2 TID=5 Iteration 4/9 Delay=23
Client #3 TID=6 Iteration 3/6 Delay=33
Client #1 TID=3 Iteration 10/20 Delay=10
Client #1 TID=3 Iteration 11/20 Delay=10
Client #2 TID=5 Iteration 5/9 Delay=23
Client #1 TID=3 Iteration 12/20 Delay=10
Client #1 TID=3 Iteration 13/20 Delay=10
Client #3 TID=6 Iteration 4/6 Delay=33
Client #2 TID=5 Iteration 6/9 Delay=23
Client #4 TID=7 Iteration 2/3 Delay=71
Client #1 TID=3 Iteration 14/20 Delay=10
Client #1 TID=3 Iteration 15/20 Delay=10
Client #1 TID=3 Iteration 16/20 Delay=10
Client #2 TID=5 Iteration 7/9 Delay=23
Client #3 TID=6 Iteration 5/6 Delay=33
Client #1 TID=3 Iteration 17/20 Delay=10
Client #1 TID=3 Iteration 18/20 Delay=10
Client #2 TID=5 Iteration 8/9 Delay=23
Client #1 TID=3 Iteration 19/20 Delay=10
Client #3 TID=6 Iteration 6/6 Delay=33
Client #1 TID=3 Iteration 20/20 Delay=10
Client #2 TID=5 Iteration 9/9 Delay=23
Client #4 TID=7 Iteration 3/3 Delay=71
    """

    events = parse_log(log_text)
    error_lines = check_global_order(events)
    
    # Get distinct client ids from the events, ensure we only have 4
    client_ids = sorted({e["client"] for e in events})
    if len(client_ids) != 4:
        print(f"[Warning] Expected exactly 4 distinct client ids but got {len(client_ids)}: {client_ids}")
        # Optionally, you can choose to only keep the first 4.
        client_ids = client_ids[:4]
    
    table = build_table(events, client_ids)
    print_table(table, client_ids)

    if error_lines:
        print("Problematic Line numbers:", error_lines)
    else:
        print("All lines have cumulative delays in the correct order.")
