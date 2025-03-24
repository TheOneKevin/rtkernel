#!/usr/bin/env python3
import json
import argparse
import sys
import os
import re
from pathlib import Path
from jinja2 import FileSystemLoader, Environment
from jinja2.exceptions import TemplateSyntaxError
from collections import defaultdict

def load_json_files(filenames):
    """
    Load and merge JSON files.
    Raises an error if duplicate keys are found across files.
    """
    merged_data = {}
    for filename in filenames:
        try:
            with open(filename, 'r') as file:
                data = json.load(file)
                # Check for duplicate keys
                for key in data:
                    if key in merged_data:
                        raise ValueError(f"Duplicate key found: '{key}' in file '{filename}'")
                # Merge data
                merged_data.update(data)
        except json.JSONDecodeError:
            raise ValueError(f"Invalid JSON format in file: {filename}")
        except Exception as e:
            raise ValueError(f"Error processing file {filename}: {str(e)}")
    return merged_data

def is_adjacent(point1, point2):
    """
    Check if two points are adjacent (4-connected neighborhood)
    Points are adjacent if they differ by 1 in exactly one coordinate,
    but not both (i.e., diagonal points are not adjacent).
    """
    x1, y1 = point1
    x2, y2 = point2
    # Calculate Manhattan distance
    manhattan_dist = abs(x1 - x2) + abs(y1 - y2)
    # Points are adjacent if Manhattan distance is exactly 1
    return manhattan_dist == 1

def process_sensors_and_segments(data):
    """
    Process the data to identify sensors and segments, and determine adjacency.
    Returns data needed for the segment_sensor_map.
    """
    # Regular expressions for sensors and segments
    sensor_pattern = re.compile(r'^([A-E])(\d+)\.(\d+)$')
    segment_pattern = re.compile(r'^seg(\d+)$')
    # Extract sensors
    sensors = {}
    # Create a spatial map for quick adjacency checks
    sensor_spatial_map = {}
    for key, coords in data.items():
        match = sensor_pattern.match(key)
        if match:
            bank = match.group(1)
            bank_idx = int(match.group(2))
            sensor_idx = int(match.group(3))
            
            # Validate indices
            if bank not in "ABCDE" or bank_idx < 1 or bank_idx > 16:
                print(f"Warning: Ignoring sensor {key} with invalid bank or index")
                continue
            sensors[key] = {
                'bank': bank,
                'bank_idx': bank_idx,
                'sensor_idx': sensor_idx,
                'coords': coords
            }
            # Map each sensor's coordinate point to its key for quick lookup
            # Sensors have unique locations as guaranteed by the problem statement
            for point in coords:
                # We need to handle floating point by rounding to a specific precision
                # Convert to tuple for hashability
                point_tuple = (round(point[0], 6), round(point[1], 6))
                sensor_spatial_map[point_tuple] = key
    # Extract segments
    segments = {}
    for key, coords in data.items():
        match = segment_pattern.match(key)
        if match:
            segment_idx = int(match.group(1))
            segments[key] = {
                'segment_idx': segment_idx,
                'coords': coords
            }
    # Sort segments by index
    sorted_segments = sorted(segments.items(), key=lambda x: x[1]['segment_idx'])
    # Create mapping of segment to adjacent sensors
    segment_to_sensors = defaultdict(set)  # Using set to avoid duplicates
    # For each segment point, check if there's a sensor adjacent to it
    for segment_key, segment_data in sorted_segments:
        segment_coords = data[segment_key]
        for segment_point in segment_coords:
            # Round to consistent precision
            seg_x, seg_y = round(segment_point[0], 6), round(segment_point[1], 6)
            # Check the 4-connected neighborhood (up, down, left, right)
            neighbors = [
                (seg_x + 1, seg_y),
                (seg_x - 1, seg_y),
                (seg_x, seg_y + 1),
                (seg_x, seg_y - 1)
            ]
            for neighbor in neighbors:
                if neighbor in sensor_spatial_map:
                    sensor_key = sensor_spatial_map[neighbor]
                    segment_to_sensors[segment_key].add(sensor_key)
    # Create the segment_sensor_map
    segment_sensor_map = []
    for segment_key, segment_data in sorted_segments:
        # Initialize 10 bytes (2 bytes per bank A-E)
        bytes_array = bytearray(10)
        # Set bits for sensors that touch this segment
        for sensor_key in segment_to_sensors[segment_key]:
            sensor_data = sensors[sensor_key]
            bank = sensor_data['bank']
            bank_idx = sensor_data['bank_idx']
            # Calculate byte index and bit position
            bank_offset = ord(bank) - ord('A')  # 0 for A, 1 for B, etc.
            byte_idx = bank_offset * 2 + (1 if bank_idx > 8 else 0)
            bit_position = bank_idx - (9 if bank_idx > 8 else 1)
            # Set the bit
            bytes_array[byte_idx] |= (1 << (7 - bit_position))
        segment_sensor_map.append((segment_data['segment_idx'], bytes_array))
    # Sort by segment index
    segment_sensor_map.sort(key=lambda x: x[0])
    return {
        'sensors': sensors,
        'segments': segments,
        'segment_sensor_map': [bytes_array for _, bytes_array in segment_sensor_map]
    }

def read_ui_layout(filename):
    """Read UI layout file and calculate width and height."""
    with open(filename, 'r') as f:
        lines = f.readlines()
    # Strip trailing newlines but keep content
    lines = [line.rstrip('\n\r') for line in lines]
    # Calculate dimensions
    height = len(lines)
    width = max(len(line) for line in lines)
    ui_string_chunks = [
        f'{line}\\r\\n' for line in lines
    ]
    return ui_string_chunks, width, height

def generate_cpp_file(template_path, ui_file, prefix, data):
    """ Generate C++ .inc file using Jinja2 template from a file. """
    try:
        # Process sensors and segments
        processed_data = process_sensors_and_segments(data)
        # Setup Jinja2 environment to load templates from filesystem
        template_dir = os.path.dirname(template_path)
        template_file = os.path.basename(template_path)
        if not template_dir:
            template_dir = '.'
        env = Environment(loader=FileSystemLoader(template_dir))
        template = env.get_template(template_file)
        # Calculate the number of segments for the array size
        segment_count = len(processed_data['segment_sensor_map'])
        # Display the UI layout
        ui_string_chunks, width, height = read_ui_layout(ui_file)
        # Render the template with the provided data
        render_data = {
            'prefix': prefix,
            'data': data,
            'processed_data': processed_data,
            'segment_count': segment_count,
            'ui_string_chunks': ui_string_chunks,
            'width': width,
            'height': height
        }
        return template.render(**render_data)
    except TemplateSyntaxError as e:
        raise ValueError(f"Error rendering template at {e.filename}:{e.lineno}: {str(e)}")
    except Exception as e:
        raise ValueError(f"Error rendering template: {str(e)}")

def main():
    parser = argparse.ArgumentParser(description='Generate C++ .inc file from JSON object coordinates')
    parser.add_argument('ns', help='Namespace prefix for the generated code')
    parser.add_argument('ui_file', help='The path to the raw UI data')
    parser.add_argument('files', nargs='+', help='JSON files to process')
    parser.add_argument('-o', '--output', help='Output file (default: stdout)', default=None)
    args = parser.parse_args()
    template = Path(__file__).parent / 'objects.inc.j2'
    try:
        # Load and merge JSON files
        merged_data = load_json_files(args.files)
        # Generate C++ code using the provided template
        cpp_code = generate_cpp_file(template, args.ui_file, args.ns, merged_data)
        # Output the generated code
        if args.output:
            with open(args.output, 'w') as file:
                file.write(cpp_code)
            print(f"Successfully generated {args.output}")
        else:
            print(cpp_code)
        return 0
    except Exception as e:
        print(f"Error: {str(e)}", file=sys.stderr)
        return 1

if __name__ == "__main__":
    sys.exit(main())
