class TrackNode:
    def __init__(self, name, node_type, sensor_id=None):
        self.name = name
        self.node_type = node_type  # 'normal', 'branch', 'merge', 'enter', 'exit'
        self.sensor_id = sensor_id  # None if not a sensor node
        self.connections = {}  # 'reverse', 'ahead', 'straight', 'curved'

class Train:
    def __init__(self, train_id, current_node_name, speed=0, direction=1):
        self.train_id = train_id
        self.current_node_name = current_node_name
        self.speed = speed  # 0-14, where 0 is stopped
        self.direction = direction  # 1 is forward, -1 is reverse
        self.distance_travelled = 0.0  # Distance traveled into current edge
        self.current_edge = None  # The edge the train is currently on
        self.next_node_name = None  # The name of the next node

class Edge:
    def __init__(self, start_node, end_node, distance):
        self.start_node = start_node
        self.end_node = end_node
        self.distance = distance

    def __str__(self):
        return f"{self.start_node}->{self.end_node}: {self.distance}mm"

class MarklinTrackSimulator:
    def __init__(self):
        self.nodes = {}
        self.edges = {}
        self.trains = {}
        self.switches = {}  # switch_id -> position ('straight' or 'curved')
        self.sensors = [0] * 80  # 80 sensors, 0-indexed
        self.speed_table = {
            0: 0,      # Stopped
            1: 30,     # Example speed values in mm/s
            2: 45,
            3: 60,
            4: 80,
            5: 100,
            6: 120,
            7: 140,
            8: 160,
            9: 180,
            10: 200,
            11: 220,
            12: 240,
            13: 260,
            14: 280,
        }
        self.time = 0  # Simulation time in milliseconds
        self.reset_sensors = False # True to reset sensors after 0x85
        self.last_active_sensors = []
        self.command_buffer: list[int] = []
        
    def load_track_layout(self, layout_text):
        """Parse the track layout from the provided text."""
        lines = layout_text.strip().split('\n')
        current_node = None
        for line in lines:
            line = line.strip()
            if not line:
                continue
            if line.startswith("node "):
                # Parse node definition
                node_name = line[5:-1].strip()
                node_type = "normal"
                sensor_id = None
                if "sensor " in node_name:
                    parts = node_name.split(":")
                    node_name = parts[0]
                    current_node = TrackNode(node_name, node_type)
                    self.nodes[node_name] = current_node
                else:
                    current_node = TrackNode(node_name, node_type)
                    self.nodes[node_name] = current_node
            elif line.startswith("sensor "):
                sensor_id = int(line.split()[1])
                current_node.sensor_id = sensor_id
            elif line.startswith("branch "):
                switch_id = int(line.split()[1])
                current_node.node_type = "branch"
                self.switches[switch_id] = "straight"  # Default to straight
            elif line.startswith("merge "):
                switch_id = int(line.split()[1])
                current_node.node_type = "merge"
            elif line.startswith("enter"):
                current_node.node_type = "enter"
            elif line.startswith("exit"):
                current_node.node_type = "exit"
            elif line.startswith("reverse "):
                reverse_node = line.split()[1]
                current_node.connections["reverse"] = reverse_node
            elif line.startswith("ahead "):
                ahead_node = line.split()[1]
                current_node.connections["ahead"] = ahead_node
            elif line.startswith("straight "):
                straight_node = line.split()[1]
                current_node.connections["straight"] = straight_node
            elif line.startswith("curved "):
                curved_node = line.split()[1]
                current_node.connections["curved"] = curved_node
            elif line.startswith("edge "):
                # Parse edge definition
                edge_def = line[5:-1].strip()
                nodes = edge_def.split()
                start_node, end_node = nodes[0], nodes[1]
            elif line.startswith("distance "):
                distance = int(line.split()[1])
                edge_key = f"{start_node}_{end_node}"
                self.edges[edge_key] = Edge(start_node, end_node, distance)
        # Second pass: Create implicit edges from node connections with zero distance
        for node_name, node in self.nodes.items():
            for connection_type, connected_node_name in node.connections.items():
                edge_key = f"{node_name}_{connected_node_name}"
                reverse_edge_key = f"{connected_node_name}_{node_name}"
                # Skip if the edge or its reverse is already defined with a distance
                if edge_key in self.edges or reverse_edge_key in self.edges:
                    continue
                # For connections that aren't reverse (which would create bidirectional edges),
                # create a zero-distance edge
                if connection_type != "reverse":
                    self.edges[edge_key] = Edge(node_name, connected_node_name, 50)
    
    def on_recv_byte(self, b: int):
        """Process a received byte."""
        self.command_buffer.append(b)
        handled = True
        result = None
        if len(self.command_buffer) == 2:
            command, value = self.command_buffer[0], self.command_buffer[1]
            if command <= 14:  # Set speed command (0-14)
                self.set_train_speed(value, command)
            elif command == 15:  # Reverse direction command
                self.reverse_train(value)
            elif command == 0x33:  # Set switch to straight
                self.set_switch(value, "straight")
            elif command == 0x34:  # Set switch to curved
                self.set_switch(value, "curved")
            else:
                handled = False
        elif len(self.command_buffer) == 1:
            command = self.command_buffer[0]
            if command == 0x85:  # Dump sensor contents
                result = self.get_sensor_bytes()
                if self.reset_sensors:
                    self.sensors = [0] * 80
                    self.reset_sensors = False
            elif command == 0xC0:  # Reset triggered sensors
                self.reset_sensors = True
            elif command == 0x60: # Go command triggered
                ...
            elif command == 0x20: # Solenoid reset command
                ...
            else:
                handled = False
        if handled:
            self.command_buffer = []
        return result
    
    def set_train_speed(self, train_id, speed):
        """Set the speed of a train."""
        if train_id in self.trains:
            self.trains[train_id].speed = speed
        else:
            raise Exception(f"Cannot find train {train_id} to set speed")
    
    def reverse_train(self, train_id):
        """Reverse the direction of a train."""
        if train_id in self.trains:
            train = self.trains[train_id]
            train.direction *= -1
            # Swap current node and next node
            if train.next_node_name:
                train.current_node_name, train.next_node_name = train.next_node_name, train.current_node_name
                train.distance_travelled = train.current_edge.distance - train.distance_travelled
        else:
            raise Exception(f"Cannot find train {train_id} to reverse")
    
    def set_switch(self, switch_id, position):
        """Set a switch to either 'straight' or 'curved'."""
        if switch_id in self.switches:
            self.switches[switch_id] = position
        else:
            raise Exception(f"Cannot find switch {switch_id}")
    
    def get_sensor_bytes(self):
        """Return sensor data as 10 bytes (80 bits, 1 bit per sensor)."""
        sensor_bytes = bytearray(10)
        for i in range(80):
            if self.sensors[i]:
                byte_index = i // 8
                bit_position = (7 - (i % 8))
                sensor_bytes[byte_index] |= (1 << bit_position)
        return sensor_bytes
    
    def get_next_node(self, node_name, train):
        """Determine the next node for a train based on its current position and switch states."""
        node = self.nodes[node_name]
        if train.direction == 1:  # Forward
            if node.node_type == "normal" or node.node_type == "enter" or node.node_type == "exit":
                return node.connections.get("ahead")
            elif node.node_type == "branch":
                switch_id = int(node.name[2:]) if node.name.startswith("BR") else None
                if switch_id and switch_id in self.switches:
                    return node.connections.get(self.switches[switch_id])
                return None
            elif node.node_type == "merge":
                return node.connections.get("ahead")
        else:  # Reverse
            return node.connections.get("reverse")
        return None
    
    def update_last_sensors(self, name: str):
        self.last_active_sensors.append(name)
        if len(self.last_active_sensors) > 5:
            self.last_active_sensors.pop(0)

    def update_train_position(self, train_id, dt):
        """Update a train's position based on its speed and the elapsed time."""
        train = self.trains[train_id]
        if train.speed == 0:
            return  # Train is stopped
        # Calculate distance to move
        speed_mm_per_sec = self.speed_table[train.speed]
        distance_to_move = speed_mm_per_sec * (dt / 1000)
        while distance_to_move > 0:
            # If we don't have a current edge, initialize it
            if not train.current_edge:
                next_node_name = self.get_next_node(train.current_node_name, train)
                if not next_node_name:
                    # No valid next node, stop the train
                    train.speed = 0
                    break
                edge_key = f"{train.current_node_name}_{next_node_name}"
                if edge_key not in self.edges:
                    # Edge doesn't exist, try reverse direction
                    edge_key = f"{next_node_name}_{train.current_node_name}"
                if edge_key in self.edges:
                    train.current_edge = self.edges[edge_key]
                    train.next_node_name = next_node_name
                    train.distance_travelled = 0.0
                else:
                    # No valid edge, stop the train
                    raise Exception(f"Halting train {train_id}: Edge {edge_key} not found")
            # Calculate how far we can move on the current edge
            remaining_on_edge = train.current_edge.distance - train.distance_travelled
            if distance_to_move <= remaining_on_edge:
                # We're still on the same edge
                train.distance_travelled += distance_to_move
                distance_to_move = 0
            else:
                # We're moving to the next edge
                distance_to_move -= remaining_on_edge
                # Check for sensor at the next node
                next_node = self.nodes[train.next_node_name]
                if next_node.sensor_id is not None:
                    self.update_last_sensors(next_node.name)
                    self.sensors[next_node.sensor_id] = 1  # Trigger sensor
                # Move to the next node
                train.current_node_name = train.next_node_name
                train.current_edge = None
                train.next_node_name = None
    
    def update(self, dt):
        """Update the simulation by dt milliseconds."""
        self.time += dt
        # Update each train's position
        for train_id in self.trains:
            self.update_train_position(train_id, dt)

if __name__ == "__main__":
    print("This file cannot be run")
