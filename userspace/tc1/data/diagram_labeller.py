#!/usr/bin/env python3
import curses
import json
import sys
import os
import argparse
from rich.console import Console
from rich.panel import Panel
from rich.text import Text
from rich.columns import Columns
from rich.padding import Padding
from collections import defaultdict

class ASCIILabeler:
    def __init__(self, diagram_path, labels_path=None):
        # Load the ASCII diagram
        with open(diagram_path, 'r', encoding='utf-8') as f:
            self.diagram = f.read().splitlines()
        
        # Initialize label storage
        self.labels = defaultdict(list)
        self.labeled_positions = {}  # Maps (y, x) to label
        
        # Color pairs for different labels (will be defined in setup_colors)
        self.color_pairs = {}
        self.next_color_pair = 1
        
        # Rainbow colors for better visual distinction
        self.rainbow_colors = [
            curses.COLOR_RED,
            curses.COLOR_YELLOW,
            curses.COLOR_GREEN,
            curses.COLOR_CYAN,
            curses.COLOR_BLUE,
            curses.COLOR_MAGENTA
        ]
        
        # Current label being assigned
        self.current_label = ""
        
        # Rich console for output
        self.console = Console()
        
        # Load existing labels if provided
        self.labels_path = labels_path
        self.load_labels()

    def setup_colors(self, stdscr):
        """Set up color pairs for curses"""
        curses.start_color()
        curses.use_default_colors()
        
    # Define a function to generate distinct colors from rainbow
    def get_color_pair(self, label):
        if label not in self.color_pairs:
                # Assign next color in rainbow sequence
                color_index = (self.next_color_pair - 1) % len(self.rainbow_colors)
                bg_color = self.rainbow_colors[color_index]
                
                # Define the color pair
                curses.init_pair(self.next_color_pair, curses.COLOR_BLACK, bg_color)
                self.color_pairs[label] = self.next_color_pair
                self.next_color_pair += 1
        
        return self.color_pairs[label]

    def draw_diagram(self, stdscr):
        """Draw the ASCII diagram with labels highlighted"""
        stdscr.clear()
        
        # Display the diagram
        for y, line in enumerate(self.diagram):
            for x, char in enumerate(line):
                # Check if this position has a label
                if (y, x) in self.labeled_positions:
                    label = self.labeled_positions[(y, x)]
                    # Use the color pair for this label
                    stdscr.addstr(y, x, char, curses.color_pair(self.get_color_pair(label)))
                else:
                    stdscr.addstr(y, x, char)
        
        # Display instructions
        height, width = stdscr.getmaxyx()
        instruction_y = len(self.diagram) + 2
        
        if instruction_y < height - 5:
            stdscr.addstr(instruction_y, 0, "Instructions:")
            stdscr.addstr(instruction_y + 1, 0, "- Click on characters to select/deselect them")
            stdscr.addstr(instruction_y + 2, 0, "- Press 'l' to set a new label")
            stdscr.addstr(instruction_y + 3, 0, "- Press 's' to save labels to JSON")
            stdscr.addstr(instruction_y + 4, 0, "- Press 'q' to quit")
            
            # Display current label
            stdscr.addstr(instruction_y + 5, 0, f"Current label: {self.current_label}")
            
            # Display existing labels in 4 columns, sorted alphabetically
            labels = sorted(list(self.labels.keys()))
            cols = 4  # Number of columns to display
            col_width = width // cols if width >= cols else 20
            
            for i, label in enumerate(labels):
                if instruction_y + 8 + (i // cols) < height:
                    # Calculate position based on column layout
                    col = i % cols
                    row = i // cols
                    col_x = col * col_width
                    
                    # Make sure we don't write beyond the screen width
                    if col_x + len(f"Label: {label}") < width:
                        stdscr.addstr(instruction_y + 8 + row, col_x, f"Label: {label}", 
                                     curses.color_pair(self.get_color_pair(label)))
        
        stdscr.refresh()

    def prompt_for_label(self, stdscr):
        """Prompt the user to enter a label"""
        height, width = stdscr.getmaxyx()
        prompt_y = len(self.diagram) + 8
        
        if prompt_y < height - 2:
            stdscr.addstr(prompt_y, 0, "Enter label: ")
            stdscr.refresh()
            
            # Create a window for text input
            input_win = curses.newwin(1, 20, prompt_y, 13)
            input_win.refresh()
            
            # Get user input
            curses.echo()
            label = input_win.getstr(0, 0, 19).decode('utf-8')
            curses.noecho()
            
            if label:
                self.current_label = label
                
                # Define a color pair for this label if it doesn't exist
                if label not in self.color_pairs:
                    bg_color = (hash(label) % 6) + 1
                    curses.init_pair(self.next_color_pair, curses.COLOR_BLACK, bg_color)
                    self.color_pairs[label] = self.next_color_pair
                    self.next_color_pair += 1

    def save_labels(self):
        """Save labels to a JSON file"""
        filename = self.labels_path
        with open(filename, 'w', encoding='utf-8') as f:
            # Convert defaultdict to regular dict for JSON serialization
            labels_dict = {label: positions for label, positions in self.labels.items()}
            json.dump(labels_dict, f, indent=2)
        
        # Show confirmation with Rich
        self.console.print(Panel(Text(f"Labels saved to {filename}", style="bold green")))
        
    def load_labels(self):
        """Load labels from a JSON file"""
        try:
            filename = self.labels_path
            with open(filename, 'r', encoding='utf-8') as f:
                labels_dict = json.load(f)
                
            # Convert the loaded dictionary to our internal format
            self.labels = defaultdict(list)
            self.labeled_positions = {}
            
            for label, positions in labels_dict.items():
                # Convert position tuples from strings back to tuples if needed
                for pos in positions:
                    # Ensure positions are tuples of integers
                    if isinstance(pos, list):
                        pos = tuple(pos)
                    
                    self.labels[label].append(pos)
                    self.labeled_positions[pos] = label
                    
            # Show confirmation when called outside of __init__
            if hasattr(self, 'console'):
                self.console.print(Panel(Text(f"Labels loaded from {filename}", style="bold green")))
                
            return True
        except Exception as e:
            if hasattr(self, 'console'):
                self.console.print(Panel(Text(f"Error loading labels: {e}", style="bold red")))
            return False

    def display_labeled_diagram(self):
        """Display the labeled diagram using Rich"""
        # Create a text representation
        text = Text()
        
        # Create a mapping between label and rainbow color index for Rich
        rich_colors = {}
        for i, label in enumerate(sorted(self.labels.keys())):
            color_index = i % 6 + 1  # Match the rainbow colors
            rich_colors[label] = color_index
        
        for y, line in enumerate(self.diagram):
            for x, char in enumerate(line):
                if (y, x) in self.labeled_positions:
                    label = self.labeled_positions[(y, x)]
                    # Get the consistent color for this label
                    color_index = rich_colors.get(label, 1)
                    color = f"black on color({color_index})"
                    text.append(char, style=color)
                else:
                    text.append(char)
            text.append("\n")
        
        # Display the diagram
        self.console.print(Panel(text, title="Labeled Diagram"))
        
        # Display the labels in 4 columns, sorted alphabetically
        label_panels = []
        for label in sorted(self.labels.keys()):
            positions = self.labels[label]
            color_index = rich_colors[label]
            color = f"black on color({color_index})"
            label_text = Text(f"{label} - {len(positions)} chars", style=f"bold {color}")
            label_panels.append(Padding(label_text, 1))
            
        # Display labels in columns
        if label_panels:
            self.console.print("Labels:")
            self.console.print(Columns(label_panels, equal=True))

    def run(self, stdscr):
        """Main function to run the interactive labeler"""
        # Set up curses
        curses.curs_set(0)  # Hide cursor
        curses.mousemask(curses.ALL_MOUSE_EVENTS)
        stdscr.keypad(True)
        
        # Set up colors
        self.setup_colors(stdscr)
        
        # Draw the initial diagram
        self.draw_diagram(stdscr)
        
        # Main loop
        while True:
            # Get user input
            key = stdscr.getch()
            
            if key == ord('q'):
                break
            elif key == ord('l'):
                self.prompt_for_label(stdscr)
                self.draw_diagram(stdscr)
            elif key == ord('s'):
                # Save labels and exit curses mode temporarily to show confirmation
                curses.endwin()
                self.save_labels()
                self.display_labeled_diagram()
                
                # Wait for user to press a key
                self.console.print("Press any key to continue...")
                input()
                
                # Reinitialize curses
                stdscr.refresh()
                self.draw_diagram(stdscr)
            elif key == curses.KEY_MOUSE:
                # Handle mouse events
                _, x, y, _, button_state = curses.getmouse()
                
                # Check if the click is within the diagram boundaries
                if 0 <= y < len(self.diagram) and 0 <= x < len(self.diagram[y]):
                    # Check if we have an active label
                    if self.current_label:
                        if (y, x) in self.labeled_positions:
                            # If this position already has this label, remove it
                            if self.labeled_positions[(y, x)] == self.current_label:
                                self.labels[self.current_label].remove((y, x))
                                if not self.labels[self.current_label]:
                                    del self.labels[self.current_label]
                                del self.labeled_positions[(y, x)]
                            else:
                                # If it has a different label, replace it
                                old_label = self.labeled_positions[(y, x)]
                                self.labels[old_label].remove((y, x))
                                if not self.labels[old_label]:
                                    del self.labels[old_label]
                                
                                self.labels[self.current_label].append((y, x))
                                self.labeled_positions[(y, x)] = self.current_label
                        else:
                            # Add this position to the current label
                            self.labels[self.current_label].append((y, x))
                            self.labeled_positions[(y, x)] = self.current_label
                        
                        self.draw_diagram(stdscr)

def main():
    # Set up argument parsing
    parser = argparse.ArgumentParser(description='Interactive ASCII diagram labeler')
    parser.add_argument('diagram_file', help='Path to the ASCII diagram file')
    parser.add_argument('labels', help='Path to a JSON file with existing labels')
    
    args = parser.parse_args()
    
    if not os.path.exists(args.diagram_file):
        print(f"Error: Diagram file '{args.diagram_file}' not found.")
        return
    
    # Initialize the labeler
    labeler = ASCIILabeler(args.diagram_file, args.labels)
    
    # Run the curses application
    curses.wrapper(labeler.run)
    
    # After exiting curses mode, display the final labeled diagram
    labeler.display_labeled_diagram()

if __name__ == "__main__":
    main()