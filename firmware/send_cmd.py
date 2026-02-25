#!/usr/bin/env python3
import serial
import time
import struct
import sys

def read_response(ser, timeout=1):
    """Read and parse response from Arduino"""
    start_time = time.time()
    buffer = bytearray()
    
    while time.time() - start_time < timeout:
        if ser.in_waiting:
            buffer.extend(ser.read(ser.in_waiting))
            
            # Try to parse response frame
            if len(buffer) >= 2:
                # Check if we have complete frame
                payload_len = buffer[1]
                expected_size = payload_len + 3  # header(1) + len(1) + payload(n) + crc(1)
                
                if len(buffer) >= expected_size:
                    # Parse response
                    cmd_type = struct.unpack_from('<H', buffer, 2)[0]
                    success = not (cmd_type & 0x0001)  # Check NACK bit
                    
                    print(f"\n📥 RESPONSE RECEIVED:")
                    print(f"  Command: 0x{cmd_type:04X}")
                    print(f"  Status: {'✅ SUCCESS' if success else '❌ FAILED'}")
                    
                    # Check for message parameter
                    if expected_size > 6:  # Has message
                        msg_len = buffer[6]  # First byte of message param
                        if msg_len > 0 and len(buffer) >= 6 + msg_len:
                            msg = buffer[7:7+msg_len-1].decode('utf-8', errors='ignore')
                            print(f"  Message: {msg}")
                    
                    # Return remaining data
                    return buffer[expected_size:]
    
    return buffer

# Find port
ports = ['/dev/ttyUSB0', '/dev/ttyACM0', '/dev/ttyACM1']
ser = None

for port in ports:
    try:
        ser = serial.Serial(port, 115200, timeout=1)
        print(f"✅ Connected to {port}")
        break
    except serial.SerialException:
        continue

if not ser:
    print("❌ Cannot open port. Close Serial Monitor first!")
    sys.exit(1)

time.sleep(2)  # Wait for Arduino reset

# Test commands
commands = [
    ("STOP", bytes([0x02, 0x01, 0x01, 0x00, 0xE9])),
    ("MOVE 1.5", bytes([0x02, 0x06, 0x02, 0x00, 0x00, 0x00, 0xC0, 0x3F, 0xE8])),
]

for name, frame in commands:
    print(f"\n📤 Sending {name}: {' '.join(f'{b:02X}' for b in frame)}")
    ser.write(frame)
    time.sleep(0.5)
    
    # Read and parse response
    read_response(ser)
    time.sleep(1)

ser.close()
print("\n✅ Done!")