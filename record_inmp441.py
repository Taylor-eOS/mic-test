import serial
import struct
import time
import wave
import numpy as np

PORT = "/dev/ttyACM0"
BAUD = 921600
DURATION_SEC = 10
SAMPLE_RATE = 16000
SYNC_WORD = 0xA55A1234
BLOCK_SAMPLES = 256

SYNC_BYTES = struct.pack("<I", SYNC_WORD)
HEADER_SIZE = 8
PAYLOAD_SIZE = BLOCK_SAMPLES * 4
PACKET_SIZE = HEADER_SIZE + PAYLOAD_SIZE

def find_sync(ser):
    window = bytearray()
    while True:
        b = ser.read(1)
        if not b:
            continue
        window += b
        if len(window) > 4:
            window = window[-4:]
        if bytes(window) == SYNC_BYTES:
            return

def read_exact(ser, n):
    buf = bytearray()
    while len(buf) < n:
        chunk = ser.read(n - len(buf))
        if not chunk:
            continue
        buf.extend(chunk)
    return bytes(buf)

def main():
    print(f"Opening {PORT} at {BAUD}...")
    ser = serial.Serial(PORT, BAUD, timeout=1)
    time.sleep(2)
    ser.reset_input_buffer()

    print("Syncing...")
    find_sync(ser)
    print("Synced.")

    samples = []
    start = time.time()

    while time.time() - start < DURATION_SEC:
        header_rest = read_exact(ser, 4)
        count = struct.unpack("<I", header_rest)[0]

        if count != BLOCK_SAMPLES:
            print(f"Bad count {count}, resyncing...")
            find_sync(ser)
            continue

        payload = read_exact(ser, count * 4)
        block = np.frombuffer(payload, dtype="<i4")
        samples.append(block)

        next4 = read_exact(ser, 4)
        if next4 != SYNC_BYTES:
            print("Lost sync, resyncing...")
            ser.reset_input_buffer()
            find_sync(ser)

    ser.close()

    if not samples:
        print("No samples captured.")
        return

    x = np.concatenate(samples).astype(np.int32)

    x = x - np.mean(x)

    sigma = np.std(x)
    if sigma > 0:
        x = np.clip(x, -4 * sigma, 4 * sigma)

    peak = np.max(np.abs(x))
    if peak == 0:
        audio16 = np.zeros_like(x, dtype=np.int16)
    else:
        audio16 = (x / peak * 32767.0).astype(np.int16)

    out = "inmp441_capture.wav"
    with wave.open(out, "wb") as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(SAMPLE_RATE)
        wf.writeframes(audio16.tobytes())

    print(f"Saved {out}")
    print(f"Samples: {len(audio16)}")
    print(f"Peak int32: {peak}")
    print(f"Mean after DC removal: {np.mean(x):.2f}")
    print(f"Std dev: {np.std(x):.2f}")

if __name__ == "__main__":
    main()
