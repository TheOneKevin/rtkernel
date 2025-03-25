#!/usr/bin/env python3

import threading
import argparse
import time
from QEMUSerialClient import QEMUSerialClient
from MarklinTrackSimulator import MarklinTrackSimulator
from TrackSimulatorUI import TrackSimulatorUI

def simulator_loop(simulator: MarklinTrackSimulator, interval_ms: float):
    while True:
        simulator.update(interval_ms)
        time.sleep(interval_ms / 1000)

def initialize_simulator(track_layout_text: str):
    simulator = MarklinTrackSimulator()
    simulator.load_track_layout(track_layout_text)
    return simulator

def main():
    parser = argparse.ArgumentParser(description="QEMU Serial Port Utility")
    parser.add_argument("pipe", type=str, help="QEMU pipe path to create (.in and .out)")
    parser.add_argument("track", type=str, help="The path to the raw track specification file")
    parser.add_argument("-c", type=str, help="Any initial commands to issue, separated by a semicolon ';'", default="")
    args = parser.parse_args()
    
    # Load track layout from file
    with open(args.track, "r") as file:
        track_layout = file.read()
    
    # Initialize simulator and QEMU client
    simulator = initialize_simulator(track_layout)
    ui = TrackSimulatorUI(simulator)
    client = QEMUSerialClient(args.pipe)
    if not client.connect():
        print("Failed to connect to QEMU")
        return
    
    # Define the byte receive callback
    def on_recv_bytes(data: bytes):
        for byte in data:
            result = simulator.on_recv_byte(byte)
            # Result is a byte array of response
            if result:
                client.send(result)
    client.receive_loop(on_recv_bytes)
    
    # Start the simulation and UI now!
    try:
        # Start the simulation in a separate thread
        sim_thread = threading.Thread(
            target=simulator_loop,
            args=(simulator, 10),
            daemon=True  # This makes the thread exit when the main program exits
        )
        sim_thread.start()
        ui.run_interactive(args.c.split(';'))
    except KeyboardInterrupt:
        ...
    finally:
        client.disconnect()

if __name__ == "__main__":
    main()
