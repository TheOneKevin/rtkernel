import os
import sys
import threading
import time
import fcntl
from typing import Optional, BinaryIO

class QEMUSerialClient:
    """Client to interact with QEMU's serial port using named pipes."""
    
    def __init__(self, pipe: str):
        """
        Initialize the QEMU serial client using named pipes.
        
        Args:
            pipe_in: Path to the named pipe for input to QEMU
            pipe_out: Path to the named pipe for output from QEMU
        """
        self.pipe_in_path = f'{pipe}.in'
        self.pipe_out_path = f'{pipe}.out'
        self.pipe_in: Optional[BinaryIO] = None
        self.pipe_out: Optional[BinaryIO] = None
        self.receive_thread: Optional[threading.Thread] = None
        self.running = False
    
    def connect(self) -> bool:
        """
        Connect to the QEMU serial port via named pipes.
        
        Returns:
            True if connection successful, False otherwise
        """
        try:
            # Check if pipes exist, create them if not
            self._ensure_pipes_exist()
            # Open the pipes
            print(f"Opening pipes: {self.pipe_in_path} (in) and {self.pipe_out_path} (out)")
            # Open the output pipe first (non-blocking)
            self.pipe_out = open(self.pipe_out_path, 'rb')
            # Then open the input pipe (blocking is fine for writing)
            self.pipe_in = open(self.pipe_in_path, 'wb')
            self.running = True
            print(f"Connected to QEMU serial port using named pipes")
            return True
        except KeyboardInterrupt:
            self.disconnect()
            return False
        except Exception as e:
            print(f"Failed to connect to QEMU pipes: {e}")
            self.disconnect()
            return False
    
    def _ensure_pipes_exist(self):
        """Check if the named pipes exist, create them if not."""
        for pipe_path in [self.pipe_in_path, self.pipe_out_path]:
            try:
                if os.path.exists(pipe_path):
                    os.remove(pipe_path)
                os.mkfifo(pipe_path)
                print(f"Created named pipe: {pipe_path}")
            except OSError as e:
                print(f"Failed to create named pipe {pipe_path}: {e}")
                raise
    
    def disconnect(self):
        """Close the connection to QEMU."""
        self.running = False
        
        if self.pipe_in:
            self.pipe_in.close()
            self.pipe_in = None
            
        if self.pipe_out:
            self.pipe_out.close()
            self.pipe_out = None
            
        print("Disconnected from QEMU serial port")
    
    def send(self, data: bytes) -> int:
        """
        Send data bytes to the QEMU serial port.

        Returns:
            Number of bytes sent
        """
        if not self.pipe_in or not self.running:
            raise RuntimeError("Not connected to QEMU")
        
        try:
            self.pipe_in.write(data)
            self.pipe_in.flush()
            return len(data)
        except BrokenPipeError as e:
            print(f"Error sending data (broken pipe): {e}")
            self.disconnect()
            return 0
        except Exception as e:
            print(f"Error sending data: {e}")
            self.disconnect()
            return 0
    
    def receive_loop(self, callback=None):
        """
        Start a background thread that receives data continuously.
        
        Args:
            callback: Optional function to call with received data.
                      If None, data is printed to stdout.
        """
        if not self.pipe_out or not self.running:
            raise RuntimeError("Not connected to QEMU")
        
        # Set the pipe to non-blocking mode for the receive loop
        fd = self.pipe_out.fileno()
        fl = fcntl.fcntl(fd, fcntl.F_GETFL)
        fcntl.fcntl(fd, fcntl.F_SETFL, fl | os.O_NONBLOCK)
        
        def _receive_worker():
            while self.running:
                try:
                    # Try to read from the pipe (non-blocking)
                    data = self.pipe_out.read(4096)
                    if data:
                        if callback:
                            callback(data)
                        else:
                            data_hex = "".join("{:02x} ".format(c) for c in data)
                            sys.stdout.buffer.write(data_hex.encode())
                            sys.stdout.buffer.flush()
                    else:
                        # No data available, sleep a bit
                        time.sleep(0.01)
                except Exception as e:
                    if self.running:
                        print(f"Error receiving data: {e}")
                    time.sleep(0.01)
        
        self.receive_thread = threading.Thread(target=_receive_worker)
        self.receive_thread.daemon = True
        self.receive_thread.start()
