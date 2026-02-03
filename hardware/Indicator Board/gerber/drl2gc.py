import argparse
import re
import os

def parse_arguments():
    """Sets up command line argument parsing."""
    parser = argparse.ArgumentParser(
        description="Convert Excellon Drill (Gerber) files to G-code for CNC drilling."
    )

    # File Arguments
    parser.add_argument("input_file", help="Path to the input Excellon drill file (.drl, .xln, etc)")
    parser.add_argument("output_file", help="Path to the output G-code file (.nc, .gcode, .tap)")

    # CNC Settings Arguments (with defaults)
    parser.add_argument("--z_safe", type=float, default=2.0, help="Safe Z travel height (mm). Default: 2.0")
    parser.add_argument("--z_drill", type=float, default=-1.5, help="Drilling Z depth (mm). Default: -1.5")
    parser.add_argument("--feed_drill", type=float, default=60.0, help="Vertical drill feed rate (mm/min). Default: 60")
    parser.add_argument("--feed_travel", type=float, default=300.0, help="Horizontal travel feed rate (mm/min). Default: 300")
    parser.add_argument("--spindle_speed", type=int, default=1000, help="Spindle speed (RPM). Default: 1000")
    
    return parser.parse_args()

def extract_coordinates(line):
    """
    Parses a single line of Excellon file to extract X and Y coordinates.
    Assumes format: X12.345Y67.890
    """
    # Regex to find X and Y values (supporting integers and decimals)
    x_match = re.search(r'X([-+]?[0-9]*\.?[0-9]+)', line)
    y_match = re.search(r'Y([-+]?[0-9]*\.?[0-9]+)', line)

    x = x_match.group(1) if x_match else None
    y = y_match.group(1) if y_match else None

    return x, y

def generate_gcode(args):
    """Reads the input file and writes the G-code output."""
    
    if not os.path.exists(args.input_file):
        print(f"Error: Input file '{args.input_file}' not found.")
        return

    print(f"Reading {args.input_file}...")
    
    gcode_lines = []
    
    # --- G-Code Header ---
    gcode_lines.append(f"(Generated from {os.path.basename(args.input_file)})")
    gcode_lines.append("G21")        # Set units to Millimeters
    gcode_lines.append("G90")        # Absolute positioning
    gcode_lines.append(f"G0 Z{args.z_safe}") # Move to safe height
    gcode_lines.append(f"M3 S{args.spindle_speed}") # Start spindle
    gcode_lines.append("G4 P1")      # Pause 1 second for spindle spin-up
    
    hole_count = 0

    with open(args.input_file, 'r') as infile:
        for line in infile:
            line = line.strip()
            
            # Skip empty lines or comments
            if not line or line.startswith(';'):
                continue
            
            # Detect Tool Changes (T commands)
            if line.startswith('T') and 'C' not in line:
                # Optionally add a pause (M0) or comment for tool change
                gcode_lines.append(f"(Tool Change Detected: {line})")
                # gcode_lines.append("M0") # Uncomment if you want the machine to pause for tool change
                continue

            # Extract Coordinates
            x, y = extract_coordinates(line)
            
            # If line contains coordinates, generate drill cycle
            if x is not None and y is not None:
                gcode_lines.append(f"(Hole {hole_count + 1})")
                
                # 1. Rapid move to X, Y
                gcode_lines.append(f"G0 X{x} Y{y}")
                
                # 2. Feed move down to Z_Drill
                gcode_lines.append(f"G1 Z{args.z_drill} F{args.feed_drill}")
                
                # 3. Rapid move retract to Z_Safe
                gcode_lines.append(f"G0 Z{args.z_safe}")
                
                hole_count += 1

    # --- G-Code Footer ---
    gcode_lines.append("M5")        # Stop spindle
    gcode_lines.append("G0 X0 Y0")  # Return to home (Optional)
    gcode_lines.append("M30")       # End program

    # Write to output file
    try:
        with open(args.output_file, 'w') as outfile:
            outfile.write('\n'.join(gcode_lines))
        print(f"Success! G-code written to '{args.output_file}'.")
        print(f"Total holes processed: {hole_count}")
        
    except IOError as e:
        print(f"Error writing output file: {e}")

if __name__ == "__main__":
    args = parse_arguments()
    generate_gcode(args)