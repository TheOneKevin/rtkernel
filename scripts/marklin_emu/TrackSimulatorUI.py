import getchlib
from rich import box
from rich.console import Group
from rich.table import Table
from rich.text import Text
from rich.live import Live
from MarklinTrackSimulator import MarklinTrackSimulator, Train

# Import the MarlinTrackSimulator from the previous code
# For brevity, assuming the TrackNode, Train, Edge, and MarlinTrackSimulator classes are defined elsewhere

class TrackSimulatorUI:
    def __init__(self, simulator: MarklinTrackSimulator):
        self.simulator: MarklinTrackSimulator = simulator
        self.command_history: list[str] = []
        self.command_input: str = ""
        self.command_result: str = ""
        self.running: bool = True
        self.now: float = 0.0
        
    def display_trains(self):
        """Display train information in a compact table."""
        table = Table(title="Trains", box=box.SIMPLE)
        table.add_column("ID", justify="center", style="cyan", no_wrap=True)
        table.add_column("Node", style="magenta")
        table.add_column("Next", style="green")
        table.add_column("Dist", justify="right", style="yellow")
        table.add_column("Speed", justify="right", style="red")
        table.add_column("Dir", justify="center")
        for train_id, train in self.simulator.trains.items():
            edge_distance = 0
            if train.current_edge:
                edge_distance = train.current_edge.distance
            # Get direction as an arrow
            direction_arrow = "→" if train.direction == 1 else "←"
            # Format the distance travelled more compactly
            distance_str = f"{train.distance_travelled:.0f}/{edge_distance:.0f}" if train.current_edge else "-"
            # Format the speed more compactly
            speed_str = f"{self.simulator.speed_table[train.speed]}" if train.speed > 0 else "0"
            table.add_row(
                str(train_id),
                train.current_node_name,
                train.next_node_name or "-",
                distance_str,
                speed_str,
                direction_arrow
            )
        return table
    
    def display_active_sensors(self):
        """Display only active sensors in a simple list."""
        active_sensors = self.simulator.last_active_sensors
        if not active_sensors:
            return "No active sensors"
        return f"Active sensors: {', '.join(active_sensors)}"
    
    def display_switches(self):
        """Display switch states in a compact format."""
        switch_rows = []
        current_row = []
        for switch_id, position in sorted(self.simulator.switches.items()):
            position_text = "[green]S[/green]" if position == "straight" else "[blue]C[/blue]"
            switch_text = f"{switch_id}:{position_text}"
            current_row.append(switch_text)
            if len(current_row) == 4:
                switch_rows.append(" ".join(current_row))
                current_row = []
        if current_row:  # Add any remaining switches
            switch_rows.append(" ".join(current_row))
        return "\n".join(switch_rows)
    
    def display_command_area(self):
        """Display command input area and result."""
        result = ""
        if self.command_result:
            style = "green" if not self.command_result.startswith("Error") else "red"
            result = f"[{style}]{self.command_result}[/{style}]"
        # Show last 3 commands in history
        history = "\n".join(self.command_history[-3:]) if self.command_history else ""
        if history:
            history = f"[dim]{history}[/dim]\n"
        return f"""
{history}{result}
[bold cyan]Command[/bold cyan]: {self.command_input}_"""
    
    def locate_train(self, train_id, node_name):
        """Set a train's location to the specified node."""
        try:
            train_id = int(train_id)
            if train_id not in self.simulator.trains:
                self.simulator.trains[train_id] = Train(train_id, node_name)
            # Update the train's position
            train = self.simulator.trains[train_id]
            train.current_node_name = node_name
            train.next_node_name = None
            train.current_edge = None
            train.distance_travelled = 0.0
            # Get the next node based on train direction and current position
            next_node = self.simulator.get_next_node(node_name, train)
            if next_node:
                train.next_node_name = next_node
                # Find the edge for this connection
                edge_key = f"{node_name}_{next_node}"
                if edge_key in self.simulator.edges:
                    train.current_edge = self.simulator.edges[edge_key]
                else:
                    # Try reverse direction
                    edge_key = f"{next_node}_{node_name}"
                    if edge_key in self.simulator.edges:
                        train.current_edge = self.simulator.edges[edge_key]
            return f"Train {train_id} located at {node_name}"
        except Exception as e:
            return f"Error: {str(e)}"
    
    def process_command(self, command: str):
        """Process user command."""
        command = command.strip()
        self.command_history.append(command)
        # Split the command into parts
        parts = command.split()
        if not parts:
            return "Enter a command (e.g., 'locate 1 A1')"
        cmd_type = parts[0].lower()
        if cmd_type == "locate" and len(parts) == 3:
            train_id = parts[1]
            node_name = parts[2].upper()  # Ensure node names are uppercase
            return self.locate_train(train_id, node_name)
        elif cmd_type == "quit" or cmd_type == "exit":
            self.running = False
            return "Exiting simulator..."
        elif cmd_type == "help":
            return "Available commands: locate <train_id> <node_name>, exit, help"
        else:
            return f"Error: Unknown command '{command}'. Type 'help' for commands."
    
    def update_display(self):
        """Update the display with current simulator state without flickering."""
        return Group(
            # Print a simple header
            Text.from_markup(f"[bold cyan]Marklin Train Track Simulator[/bold cyan] - Time: {self.simulator.time/1000:.1f}s"),
            Text.from_markup("=" * 50),
            # Print train information
            self.display_trains(),
            # Print active sensors
            Text.from_markup(f"[yellow]{self.display_active_sensors()}[/yellow]"),
            # Print switch states
            Text.from_markup("[magenta]Switch States:[/magenta]"),
            Text.from_markup(self.display_switches()),
            # Print command area
            Text.from_markup("\n" + "=" * 50),
            Text.from_markup(self.display_command_area()),
        )

    def run_interactive(self):
        """Run the UI in interactive mode, processing keyboard input."""
        # Setup terminal for reading single characters
        # Update display once to show initial state
        with Live(self.update_display(), screen=True, refresh_per_second=20) as live:
            try:
                while self.running:
                    key = getchlib.getkey(False, echo=False)
                    # Process key input
                    if key == '\r' or key == '\n':  # Enter key
                        try:
                            self.command_result = self.process_command(self.command_input)
                        except Exception as e:
                            self.command_result = str(e)
                        self.command_input = ""
                    elif key == '\x7f':  # Backspace key
                        self.command_input = self.command_input[:-1]
                    elif key == '\x03':  # Ctrl-C
                        self.running = False
                    elif key.isprintable():
                        self.command_input += key
                    # Update display
                    live.update(self.update_display())
            except KeyboardInterrupt:
                ...
            finally:
                print("Simulator closed.")

if __name__ == "__main__":
    print("Cannot run this file")
