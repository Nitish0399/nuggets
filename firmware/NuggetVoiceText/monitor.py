import argparse
from pathlib import Path
from time import sleep, time

from serial import Serial, SerialException


def main():
    parser = argparse.ArgumentParser(description="Monitor Nugget console replies and synchronize TLS time.")
    parser.add_argument("port")
    parser.add_argument("--probe", action="store_true")
    args = parser.parse_args()
    while True:
        try:
            with Serial(args.port, baudrate=115200, timeout=0.5) as port:
                port.dtr = True
                port.rts = True
                sleep(0.5)
                port.write(f"t{int(time())}\n".encode("ascii"))
                if args.probe:
                    port.write(b"w\n")
                print("Serial console connected. Say Hey Bubo or touch the sensor.", flush=True)
                while True:
                    line = port.readline().decode(errors="replace").strip()
                    if line:
                        print(line, flush=True)
        except (SerialException, OSError) as error:
            print(f"Serial disconnected: {error}. Retrying in two seconds.", flush=True)
            sleep(2)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
