"""Exercise the station's QR layout using an OpenCV matrix in the host build."""
from pathlib import Path
import sys
import cv2

url = "http://192.0.2.123:80/#12345678"
if sys.argv[1] == "prepare":
    params = cv2.QRCodeEncoder_Params()
    params.correction_level = cv2.QRCodeEncoder_CORRECT_LEVEL_M
    matrix = cv2.QRCodeEncoder_create(params).encode(url)[2:-2, 2:-2]
    assert matrix.shape[0] == matrix.shape[1] <= 33
    Path(".pio/qr.raw").write_bytes(bytes([len(matrix)]) + matrix.tobytes())
else:
    screen = cv2.imread(".pio/lan.png")
    for frame in [screen, cv2.rotate(screen, cv2.ROTATE_180)]:
        decoded = cv2.QRCodeDetector().detectAndDecode(frame)[0]
        assert decoded == url, decoded
    print("QR layout and rotated QR OK")
