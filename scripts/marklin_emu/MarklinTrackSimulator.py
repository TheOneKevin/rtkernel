from typing import Literal
from dataclasses import dataclass, field

@dataclass
class TrackNode:
    name: str
    node_type: Literal['normal', 'branch', 'merge', 'enter', 'exit']
    sensor_id: int | None = None # None if not a sensor node
    connections: dict[Literal['reverse', 'ahead', 'straight', 'curved'], str] = field(default_factory=dict)

@dataclass
class Edge:
    start_node: str
    end_node: str
    distance: int # in mm

    def __str__(self):
        return f"{self.start_node}->{self.end_node}: {self.distance}mm"

@dataclass
class Train:
    train_id: int
    current_node_name: str
    speed: int = 0  # 0-14, where 0 is stopped
    direction: Literal[1, -1] = 1  # 1 is forward, -1 is reverse
    distance_travelled: float = 0.0  # Distance traveled into current edge
    current_edge: Edge | None = None  # The edge the train is currently on
    next_node_name: str | None = None  # The name of the next node

class MarklinTrackSimulator:
    def __init__(self):
        self.nodes: dict[str, TrackNode] = {}
        self.edges: dict[str, Edge] = {}
        self.trains: dict[int, Train] = {}
        self.switches = {}  # switch_id -> position ('straight' or 'curved')
        self.sensors = [0] * 80  # 80 sensors, 0-indexed
        self.speed_table = {
            0: 0,      # Stopped
            1: 40,     # Example speed values in mm/s
            2: 80,
            3: 120,
            4: 160,
            5: 200,
            6: 240,
            7: 280,
            8: 320,
            9: 360,
            10: 400,
            11: 440,
            12: 480,
            13: 520,
            14: 550,
        }
        self.time = 0  # Simulation time in milliseconds
        self.reset_sensors = False # True to reset sensors after 0x85
        self.last_active_sensors = []
        self.command_buffer: list[int] = []
        
    def load_track_layout(self, layout_text: str):
        """Parse the track layout from the provided text."""
        lines = layout_text.strip().split('\n')
        current_node: TrackNode = TrackNode('', 'normal')
        start_node, end_node = '', ''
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
        # Second pass: Create all the edge nodes with implicit distances
        for node_name, node in self.nodes.items():
            reverse_node = self.nodes[node_name].connections["reverse"]
            for connection_type, connected_node_name in node.connections.items():
                # Skip reverse edges as those are not physical
                if connection_type == "reverse":
                    continue
                # Grab the reverse edge. Only add the implicit edge if the reverse
                # exists, but the forward does not.
                edge_key = f"{node_name}_{connected_node_name}"
                reverse_connect = self.nodes[connected_node_name].connections["reverse"]
                reverse_edge_key = f"{reverse_connect}_{reverse_node}"
                if not reverse_edge_key in self.edges or edge_key in self.edges:
                    continue
                reverse = self.edges[reverse_edge_key]
                self.edges[edge_key] = Edge(node_name, connected_node_name, reverse.distance)
    
    def on_recv_byte(self, b: int):
        """Process a received byte."""
        self.command_buffer.append(b)
        handled = True
        result = None
        # with open("output", "a") as f:
            # f.write(f"Received byte: {b}\n")
        if len(self.command_buffer) == 2:
            command, value = self.command_buffer[0], self.command_buffer[1]
            if 0 <= command <= 14:  # Set speed command (0-14)
                self.set_train_speed(value, command)
            elif 16 <= command <= 30:  # Set speed command with light on
                self.set_train_speed(value, command - 16)
            elif command == 15:  # Reverse direction command
                self.reverse_train(value)
            elif command == 0x21:  # Set switch to straight
                self.set_switch(value, "straight")
            elif command == 0x22:  # Set switch to curved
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
            train.direction = 1 if train.direction == -1 else -1
            # Swap current node and next node
            if train.next_node_name and train.current_edge:
                rev_cur_node = self.nodes[train.current_node_name].connections["reverse"]
                rev_nxt_node = self.nodes[train.next_node_name].connections["reverse"]
                rev_edge = self.edges[f"{rev_nxt_node}_{rev_cur_node}"]
                train.current_node_name, train.next_node_name = rev_nxt_node, rev_cur_node
                train.current_edge = rev_edge
                train.distance_travelled = rev_edge.distance - train.distance_travelled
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
        if True:  # Forward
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
            elif train.next_node_name:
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
