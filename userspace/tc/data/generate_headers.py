import json
import os
import re
from jinja2 import Template

# Template for the entire .inc file
UI_DATA_TEMPLATE = """// Generated UI data include file

// UI Layout definition
static const int tracka_ui_width = {{ width }};
static const int tracka_ui_height = {{ height }};
static const char* tracka_ui = 
{% for chunk in ui_string_chunks %}    "{{ chunk }}"{% if not loop.last %}
{% else %};
{% endif %}{% endfor %}

// -----------------
// Sensor Data
// -----------------
{% for bank, bank_data in sensors_data.items() %}
{% for sensor_id, points in bank_data.items() %}
static const unsigned char sensor_points_{{ bank }}_{{ sensor_id }}[] = {
{% for point in points %}    {{ point.x }}, {{ point.y }}{% if not loop.last %},{% endif %}
{% endfor %}    , 255, 255  // Terminator
};
{% endfor %}
{% endfor %}

// Sensor bank lookup function
const unsigned char* get_coords_for_sensor(char bank, int id) {
    switch(bank) {
{% for bank, bank_data in sensors_data.items() %}        case '{{ bank }}':
            switch(id) {
{% for sensor_id, points in bank_data.items() %}                case {{ sensor_id }}:
                    return sensor_points_{{ bank }}_{{ sensor_id }};
{% endfor %}                default:
                    return nullptr;
            }
{% endfor %}        default:
            return nullptr;
    }
}

// -----------------
// Switch Data
// -----------------
{% for switch_type, switch_data in switches_data.items() %}
{% for switch_id, points in switch_data.items() %}
static const unsigned char switch_points_{{ switch_type }}_{{ switch_id }}[] = {
{% for point in points %}    {{ point.x }}, {{ point.y }}{% if not loop.last %},{% endif %}
{% endfor %}    , 255, 255  // Terminator
};
{% endfor %}
{% endfor %}

// Switch lookup function
const unsigned char* get_coords_for_switch(int switch_id) {
    // Regular switches
{% for switch_id, points in switches_data.regular.items() %}    if (switch_id == {{ switch_id }})
        return switch_points_regular_{{ switch_id }};
{% endfor %}
    
    // 9A-9B switches
{% for switch_id, points in switches_data['9a9b'].items() %}    if (switch_id == 0x{{ switch_id }})
        return switch_points_9a9b_{{ switch_id }};
{% endfor %}
    
    // 99-9C switches
{% for switch_id, points in switches_data['999c'].items() %}    if (switch_id == 0x{{ switch_id }})
        return switch_points_999c_{{ switch_id }};
{% endfor %}
    
    return nullptr;  // Switch not found
}

const unsigned char* get_coords_for_switch_head(char type) {
    // SC switches
{% for switch_id, points in switches_data.sc.items() %}    if (type == '{{ switch_id }}')
        return switch_points_sc_{{ switch_id }};
{% endfor %}
    return nullptr;
}
"""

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

def process_sensor_file(filename):
    """Process the sensor JSON file and organize data by bank and sensor ID."""
    with open(filename, 'r') as f:
        data = json.load(f)
    
    # Organize sensors by bank and ID
    sensors_by_bank = {}
    
    sensor_pattern = re.compile(r'([A-Z])(\d+(?:\.\d+)*)')
    
    for label, coordinates_list in data.items():
        match = sensor_pattern.match(label)
        if match:
            bank = match.group(1)
            sensor_ids_str = match.group(2)
            
            # Split combined sensor IDs like 1.2 into individual IDs
            sensor_ids = [int(x) for x in sensor_ids_str.split('.')]
            
            if bank not in sensors_by_bank:
                sensors_by_bank[bank] = {}
            
            # For each sensor ID in the combined label
            for sensor_id in sensor_ids:
                if sensor_id not in sensors_by_bank[bank]:
                    sensors_by_bank[bank][sensor_id] = []
                
                # Add all coordinates for this sensor
                for coord in coordinates_list:
                    y, x = coord  # Coordinates are [y, x] (row, column)
                    sensors_by_bank[bank][sensor_id].append({"x": x, "y": y})
    
    return sensors_by_bank

def process_switch_file(filename, switch_type):
    """Process a switch JSON file and organize data by switch ID."""
    with open(filename, 'r') as f:
        data = json.load(f)
    
    # Organize switches by ID
    switches_by_id = {}
    
    # Special case for SC file
    if switch_type == "sc":
        return data  # Return raw data to be processed separately
    
    switch_pattern = re.compile(r'SW(\d+(?:[A-Z])?)')
    
    for label, coordinates_list in data.items():
        match = switch_pattern.match(label)
        if match:
            switch_id_str = match.group(1)
            
            # Convert to integer if it's a numeric ID
            try:
                switch_id = int(switch_id_str)
            except ValueError:
                switch_id = switch_id_str  # Keep as string for special switches
            
            if switch_id not in switches_by_id:
                switches_by_id[switch_id] = []
            
            # Add all coordinates for this switch
            for coord in coordinates_list:
                y, x = coord  # Coordinates are [y, x] (row, column)
                switches_by_id[switch_id].append({"x": x, "y": y})
    
    return switches_by_id

def process_sc_data(raw_data):
    """Process S and C type switch data."""
    sc_data = {}
    
    for label, coordinates_list in raw_data.items():
        # S and C labels
        if label == "S" or label == "C":
            points = []
            for coord in coordinates_list:
                y, x = coord  # Coordinates are [y, x] (row, column)
                points.append({"x": x, "y": y})
            sc_data[label] = points
    
    return sc_data

def main():
    # Read UI layout
    ui_string_chunks, width, height = read_ui_layout("tracka_ui.txt")
    print(f"Read UI layout with dimensions {width}x{height}")
    
    # Process sensor data
    try:
        sensors_data = process_sensor_file("tracka_ui_sensors.json")
        print(f"Processed sensor data with {sum(len(bank) for bank in sensors_data.values())} sensors")
    except Exception as e:
        print(f"Error processing sensor data: {e}")
        sensors_data = {}
    
    # Process switch data
    switches_data = {
        "regular": {},
        "9a9b": {},
        "999c": {},
        "sc": {}
    }
    
    switch_files = [
        ("tracka_ui_switches.json", "regular"),
        ("tracka_ui_switches_9a9b.json", "9a9b"),
        ("tracka_ui_switches_999c.json", "999c")
    ]
    
    for file_name, switch_type in switch_files:
        try:
            switches_data[switch_type] = process_switch_file(file_name, switch_type)
            print(f"Processed {switch_type} switch data with {len(switches_data[switch_type])} switches")
        except Exception as e:
            print(f"Error processing {switch_type} switch data: {e}")
            switches_data[switch_type] = {}
    
    # Process S and C type switch data separately
    try:
        raw_sc_data = process_switch_file("tracka_ui_switches_sc.json", "sc")
        switches_data["sc"] = process_sc_data(raw_sc_data)
        print(f"Processed S and C type switch data with {len(switches_data['sc'])} types")
    except Exception as e:
        print(f"Error processing S and C type switch data: {e}")
        switches_data["sc"] = {}
    # Generate the single .inc file using the template
    template = Template(UI_DATA_TEMPLATE)
    output = template.render(
        width=width,
        height=height,
        ui_string_chunks=ui_string_chunks,
        sensors_data=sensors_data,
        switches_data=switches_data
    )
    
    with open("ui_data.inc", 'w') as f:
        f.write(output)
    
    print("Generated ui_data.inc")

if __name__ == "__main__":
    main()