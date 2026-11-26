# ESP32 radar screen
# Reads lines "DATA,angle,distance,level" from the ESP32 serial port
# (level: 0 = clear, 1 = warning, 2 = alert) and draws a classic green radar.

import math
import serial      # pip: pyserial
import pygame      # pip: pygame

# ===== SETTINGS =====
PORT_URL = "rfc2217://localhost:4000"   # Wokwi simulator. Real board later: "COM3"
BAUD = 115200
MAX_RANGE_CM = 1000       # distance at the edge of the screen (grid)
SENSOR_RANGE_CM = 600     # how far the sensor can see
WARNING_CM = 300          # early warning zone (keep same as ESP32 code)
ALERT_CM = 100            # alert zone (keep same as ESP32 code)
UNIT = "cm"               # label only; change to "m" to pretend a 1:100 model
FADE_MS = 3000          # how long a detected dot stays visible
WIDTH, HEIGHT = 800, 460

# ===== COLORS (R, G, B) =====
BACKGROUND = (0, 15, 0)
GRID = (0, 90, 0)
SWEEP = (0, 255, 0)
DOT = (0, 255, 0)
WARNING_DOT = (255, 200, 0)
ALERT_DOT = (255, 40, 40)
SENSOR_RING = (0, 160, 160)
LEVEL_COLORS = [DOT, WARNING_DOT, ALERT_DOT]   # index = level 0, 1, 2

# ===== SCREEN SETUP =====
pygame.init()
screen = pygame.display.set_mode((WIDTH, HEIGHT))
pygame.display.set_caption("ESP32 Radar")
font = pygame.font.SysFont("consolas", 18)
clock = pygame.time.Clock()
CENTER = (WIDTH // 2, HEIGHT - 40)
RADIUS = WIDTH // 2 - 40

# ===== SERIAL CONNECTION =====
port = serial.serial_for_url(PORT_URL, baudrate=BAUD, timeout=0)
buffer = ""

# ===== STATE =====
current_angle = 0
current_distance = -1.0
current_level = 0
dots = []   # list of (angle, distance, level, time_ms)


# ===== HELPER FUNCTIONS =====
def polar_to_screen(angle_deg, distance_cm):
    """Convert radar angle + distance to an (x, y) pixel on the screen."""
    r = distance_cm / MAX_RANGE_CM * RADIUS
    rad = math.radians(angle_deg)
    x = CENTER[0] + r * math.cos(rad)
    y = CENTER[1] - r * math.sin(rad)   # minus, because screen y grows downwards
    return (int(x), int(y))


def read_serial_lines():
    """Read everything waiting on the serial port and return full lines."""
    global buffer
    data = port.read(port.in_waiting or 1)
    buffer += data.decode(errors="ignore")
    lines = buffer.split("\n")
    buffer = lines.pop()          # last piece may be unfinished, keep it
    return [line.strip() for line in lines]


def handle_line(line):
    """Parse one 'DATA,angle,distance,level' line."""
    global current_angle, current_distance, current_level
    if not line.startswith("DATA,"):
        return
    parts = line.split(",")
    if len(parts) != 4:
        return
    current_angle = int(parts[1])
    current_distance = float(parts[2])
    current_level = int(parts[3])
    if 0 < current_distance <= SENSOR_RANGE_CM:
        dots.append((current_angle, current_distance, current_level,
                     pygame.time.get_ticks()))


def ring(distance_cm, color, width):
    """Draw a half circle at the given distance."""
    r = int(distance_cm / MAX_RANGE_CM * RADIUS)
    pygame.draw.circle(screen, color, CENTER, r, width,
                       draw_top_left=True, draw_top_right=True)
    return r


def draw_grid():
    for step in range(1, 5):                       # 4 range rings
        r = ring(MAX_RANGE_CM * step // 4, GRID, 1)
        label = font.render(f"{MAX_RANGE_CM * step // 4}", True, GRID)
        screen.blit(label, (CENTER[0] + r - 20, CENTER[1] + 5))
    ring(ALERT_CM, ALERT_DOT, 1)                   # red alert zone
    ring(WARNING_CM, WARNING_DOT, 1)               # yellow warning zone
    ring(SENSOR_RANGE_CM, SENSOR_RING, 2)          # sensor limit
    unit = font.render(UNIT, True, GRID)
    screen.blit(unit, (20, CENTER[1] + 5))
    for angle in range(0, 181, 30):                # angle lines every 30 deg
        pygame.draw.line(screen, GRID, CENTER,
                         polar_to_screen(angle, MAX_RANGE_CM), 1)


def draw_dots():
    now = pygame.time.get_ticks()
    dots[:] = [d for d in dots if now - d[3] < FADE_MS]   # forget old dots
    for angle, distance, level, t in dots:
        fade = 1 - (now - t) / FADE_MS                    # 1 = new, 0 = old
        base = LEVEL_COLORS[level]
        color = tuple(int(c * fade) for c in base)
        pygame.draw.circle(screen, color, polar_to_screen(angle, distance), 6)


def draw_text():
    dist_text = "---" if current_distance < 0 else f"{current_distance:.1f} {UNIT}"
    info = font.render(f"Angle: {current_angle} deg   Distance: {dist_text}",
                       True, SWEEP)
    screen.blit(info, (20, 15))
    if current_level == 2:
        status = font.render("!!! ALERT !!!", True, ALERT_DOT)
        screen.blit(status, (WIDTH - 170, 15))
    elif current_level == 1:
        status = font.render("WARNING", True, WARNING_DOT)
        screen.blit(status, (WIDTH - 170, 15))


# ===== MAIN LOOP =====
running = True
while running:
    for event in pygame.event.get():
        if event.type == pygame.QUIT:
            running = False

    for line in read_serial_lines():
        handle_line(line)

    screen.fill(BACKGROUND)
    draw_grid()
    draw_dots()
    pygame.draw.line(screen, SWEEP, CENTER,
                     polar_to_screen(current_angle, MAX_RANGE_CM), 3)
    draw_text()
    pygame.display.flip()
    clock.tick(60)        # 60 frames per second

port.close()
pygame.quit()
