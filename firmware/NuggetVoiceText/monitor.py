import argparse
from time import sleep, time

from serial import Serial


def main() -> None:
    parser = argparse.ArgumentParser(description="Start and monitor a USB-connected Nugget voice test.")
    parser.add_argument("port", help="USB serial device, for example /dev/cu.usbmodem1101")
    parser.add_argument("--probe", action="store_true", help="Check Wi-Fi and HTTPS after wake detection starts")
    args = parser.parse_args()

    with Serial(args.port, baudrate=115200, timeout=0.5) as port:
        sleep(0.4)
        port.write(f"t{int(time())}\ns\n".encode("ascii"))
        probe = args.probe
        while True:
            line = port.readline().decode(errors="replace").strip()
            if line:
                print(line, flush=True)
            if probe and "Listening locally for Hey Bubo" in line:
                port.write(b"w\n")
                probe = False


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        pass
