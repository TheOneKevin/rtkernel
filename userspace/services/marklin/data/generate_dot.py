#!/usr/bin/env python3

import re
import sys
from pathlib import Path

def parse_tracka_file(file_path):
    """Parse a track layout file and return its components."""
    with open(file_path, 'r') as f:
        content = f.read()
    
    # Extract node definitions
    node_pattern = re.compile(r'node (\w+):\s+(\w+) (\d+|\w+)\s+reverse (\w+)\s+ahead (\w+)')
    nodes = node_pattern.findall(content)
    
    # Extract branch definitions
    branch_pattern = re.compile(r'node (\w+):\s+branch (\d+)\s+reverse (\w+)\s+straight (\w+)\s+curved (\w+)')
    branches = branch_pattern.findall(content)
    
    # Extract merge definitions
    merge_pattern = re.compile(r'node (\w+):\s+merge (\d+)\s+reverse (\w+)\s+ahead (\w+)')
    merges = merge_pattern.findall(content)
    
    # Extract enter/exit definitions
    enter_pattern = re.compile(r'node (\w+):\s+enter\s+reverse (\w+)\s+ahead (\w+)')
    enters = enter_pattern.findall(content)
    
    exit_pattern = re.compile(r'node (\w+):\s+exit\s+reverse (\w+)')
    exits = exit_pattern.findall(content)
    
    # Extract edge definitions
    edge_pattern = re.compile(r'edge (\w+) (\w+):\s+distance (\d+) mm')
    edges = edge_pattern.findall(content)
    
    return {
        'nodes': nodes,
        'branches': branches,
        'merges': merges,
        'enters': enters,
        'exits': exits,
        'edges': edges
    }

def create_dot_graph(track_data):
    """Create a DOT graph from the parsed track data."""
    dot = ['digraph TrackLayout {']
    dot.append('    layout="neato";')
    dot.append('    overlap=scale;')
    dot.append('    rankdir=LR;')
    dot.append('    node [shape=box, style=filled];')
    dot.append('    edge [color=black];')
    dot.append('')
    
    # Node attributes based on type
    node_types = {}
    
    # Regular nodes
    for node_id, node_type, sensor_id, reverse, ahead in track_data['nodes']:
        if node_type == 'sensor':
            node_types[node_id] = {'type': 'sensor', 'color': 'lightblue'}
    
    # Branch nodes
    for node_id, branch_id, reverse, straight, curved in track_data['branches']:
        node_types[node_id] = {'type': 'branch', 'color': 'orange'}
    
    # Merge nodes
    for node_id, merge_id, reverse, ahead in track_data['merges']:
        node_types[node_id] = {'type': 'merge', 'color': 'yellow'}
    
    # Enter nodes
    for node_id, reverse, ahead in track_data['enters']:
        node_types[node_id] = {'type': 'enter', 'color': 'green'}
    
    # Exit nodes
    for node_id, reverse in track_data['exits']:
        node_types[node_id] = {'type': 'exit', 'color': 'red'}
    
    # Add node definitions with appropriate colors
    for node_id, info in node_types.items():
        dot.append(f'    {node_id} [label="{node_id}\\n{info["type"]}", fillcolor="{info["color"]}"];')
    
    dot.append('')
    
    # Track edges to avoid duplicates
    added_edges = set()
    
    # Add forward edges from regular nodes
    for node_id, _, _, reverse, ahead in track_data['nodes']:
        edge_key = (node_id, ahead)
        if edge_key not in added_edges:
            dot.append(f'    {node_id} -> {ahead};')
            added_edges.add(edge_key)
            
        rev_edge_key = (node_id, reverse)
        if rev_edge_key not in added_edges:
            dot.append(f'    {node_id} -> {reverse} [label="reverse", style=dashed];')
            added_edges.add(rev_edge_key)
    
    # Add forward edges from branch nodes
    for node_id, _, reverse, straight, curved in track_data['branches']:
        straight_key = (node_id, straight)
        if straight_key not in added_edges:
            dot.append(f'    {node_id} -> {straight};')
            added_edges.add(straight_key)
            
        curved_key = (node_id, curved)
        if curved_key not in added_edges:
            dot.append(f'    {node_id} -> {curved};')
            added_edges.add(curved_key)
            
        rev_edge_key = (node_id, reverse)
        if rev_edge_key not in added_edges:
            dot.append(f'    {node_id} -> {reverse} [label="reverse", style=dashed];')
            added_edges.add(rev_edge_key)
    
    # Add forward edges from merge nodes
    for node_id, _, reverse, ahead in track_data['merges']:
        edge_key = (node_id, ahead)
        if edge_key not in added_edges:
            dot.append(f'    {node_id} -> {ahead};')
            added_edges.add(edge_key)
            
        rev_edge_key = (node_id, reverse)
        if rev_edge_key not in added_edges:
            dot.append(f'    {node_id} -> {reverse} [label="reverse", style=dashed];')
            added_edges.add(rev_edge_key)
    
    # Add forward edges from enter nodes
    for node_id, reverse, ahead in track_data['enters']:
        edge_key = (node_id, ahead)
        if edge_key not in added_edges:
            dot.append(f'    {node_id} -> {ahead};')
            added_edges.add(edge_key)
            
        rev_edge_key = (node_id, reverse)
        if rev_edge_key not in added_edges:
            dot.append(f'    {node_id} -> {reverse} [label="reverse", style=dashed];')
            added_edges.add(rev_edge_key)
    
    # Add forward edges from exit nodes
    for node_id, reverse in track_data['exits']:
        rev_edge_key = (node_id, reverse)
        if rev_edge_key not in added_edges:
            dot.append(f'    {node_id} -> {reverse} [label="reverse", style=dashed];')
            added_edges.add(rev_edge_key)
    
    # Add edge distance labels
    dot.append('')
    dot.append('    # Edge distances')
    
    for src, dst, distance in track_data['edges']:
        # Find existing edges and add distance information
        for i, line in enumerate(dot):
            if line.startswith(f'    {src} -> {dst}') and 'label=' not in line:
                # Add distance to label or create new label
                if line.strip().endswith(';'):
                    dot[i] = line.replace(';', f' [label="{distance} mm"];')
                else:
                    # If there's already a bracket, add to existing attributes
                    dot[i] = line.replace(']', f', label="{distance} mm"]')
                break
    
    dot.append('}')
    
    return '\n'.join(dot)

def main():
    if len(sys.argv) < 2:
        print(f"Usage: {sys.argv[0]} <tracka_file> [output_dot_file]")
        sys.exit(1)
    
    input_file = sys.argv[1]
    
    if len(sys.argv) >= 3:
        output_file = sys.argv[2]
    else:
        # Use the input filename with .dot extension
        input_path = Path(input_file)
        output_file = str(input_path.with_suffix('.dot'))
    
    track_data = parse_tracka_file(input_file)
    dot_graph = create_dot_graph(track_data)
    
    with open(output_file, 'w') as f:
        f.write(dot_graph)
    
    print(f"DOT graph written to {output_file}")
    print("You can visualize this with tools like Graphviz:")
    print(f"  dot -Tpng {output_file} -o track_layout.png")
    print(f"  dot -Tsvg {output_file} -o track_layout.svg")

if __name__ == "__main__":
    main()