#!/usr/bin/env python3
"""
═══════════════════════════════════════════════════════════════════════════════
  Snake Game — Controlador Físico (Raspberry Pi 3 + Freenove Projects Board)
═══════════════════════════════════════════════════════════════════════════════
  Conecta ao WiFi da ESP32 e envia comandos via WebSocket (porta 81).
  
  HARDWARE:
    • Joystick analógico (ADS7830 ADC via I2C) → direções da cobra
    • GPIO 16  → Start (começar jogo)
    • GPIO 21  → Pause (pausar / retomar)
    • GPIO 26  → Restart (reiniciar jogo)
    • GPIO 20  → Speed (alterna velocidade: Lento → Normal → Rápido → Turbo)
  
  DEPENDÊNCIAS:
    pip3 install RPi.GPIO smbus2 websocket-client
═══════════════════════════════════════════════════════════════════════════════
"""

import time
import threading
import signal
import sys

import RPi.GPIO as GPIO
import smbus2 as smbus
import websocket

# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  CONFIGURAÇÃO                                                           ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

# --- Conexão WebSocket (ESP32 Access Point) --------------------------------
ESP32_WS_URL   = "ws://192.168.4.1:81"
RECONNECT_DELAY = 3       # Segundos entre tentativas de reconexão

# --- Botões GPIO (BCM) → Ações do jogo ------------------------------------
PIN_START   = 16   # Começar jogo
PIN_PAUSE   = 21   # Pausar / retomar
PIN_RESTART = 26   # Reiniciar jogo
PIN_SPEED   = 20   # Alternar velocidade

DEBOUNCE_MS = 200  # Debounce de botões (ms)

# --- Joystick (ADS7830 ADC via I2C) ----------------------------------------
I2C_BUS       = 1       # /dev/i2c-1
ADC_ADDRESS   = 0x48    # Endereço I2C padrão do ADS7830
JOYSTICK_X_CH = 0       # Canal ADC para eixo X
JOYSTICK_Y_CH = 1       # Canal ADC para eixo Y
DEAD_ZONE     = 40      # Zona morta central (128 ± 40 → sem movimento)
JOY_POLL_S    = 0.08    # Intervalo de leitura do joystick (80ms)

# --- Velocidades disponíveis (ciclo) ---------------------------------------
SPEED_PRESETS = [
    ("Lento",  200),
    ("Normal", 100),
    ("Rápido",  50),
    ("Turbo",   20),
]

# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  ADS7830 — LEITURA DO ADC VIA I2C                                      ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

class ADS7830:
    """Driver simples para o ADC ADS7830 (8-bit, 8 canais, I2C)."""

    def __init__(self, bus_num=I2C_BUS, address=ADC_ADDRESS):
        self.bus = smbus.SMBus(bus_num)
        self.address = address

    def read(self, channel):
        """
        Lê valor analógico (0–255) de um canal single-ended do ADS7830.
        
        O command byte do ADS7830 usa a seguinte codificação:
          Bit 7    : SD = 1 (single-ended)
          Bits 6-4 : Seleção de canal (mapeamento não-linear do datasheet)
          Bits 3-2 : PD1/PD0 = 01 (referência interna OFF, ADC ON)
        """
        # Mapeamento de canal conforme datasheet do ADS7830
        command = 0x84 | (((channel << 2 | channel >> 1) & 0x07) << 4)
        self.bus.write_byte(self.address, command)
        return self.bus.read_byte(self.address)

    def close(self):
        self.bus.close()


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  WEBSOCKET — CONEXÃO COM A ESP32                                        ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

ws_app = None
ws_connected = False


def send_cmd(cmd):
    """Envia comando texto ao WebSocket da ESP32 (se conectado)."""
    global ws_app, ws_connected
    if ws_connected and ws_app and ws_app.sock:
        try:
            ws_app.send(cmd)
            print(f"  ⟶  {cmd}")
        except Exception as e:
            print(f"  ✖  Erro ao enviar '{cmd}': {e}")


def on_ws_open(wsapp):
    global ws_connected
    ws_connected = True
    print("🟢 [WS] Conectado à ESP32!")
    send_cmd("sync")  # Solicita estado completo ao conectar


def on_ws_close(wsapp, close_code, close_msg):
    global ws_connected
    ws_connected = False
    print(f"🔴 [WS] Desconectado (code={close_code})")


def on_ws_error(wsapp, error):
    print(f"⚠️  [WS] Erro: {error}")


def on_ws_message(wsapp, message):
    # Recebemos dados binários do full-state, mas não precisamos processar
    # (o Raspberry Pi é só controlador, não renderiza o jogo)
    pass


def websocket_thread():
    """Thread que mantém a conexão WebSocket com auto-reconnect."""
    global ws_app
    while True:
        try:
            print(f"🔄 [WS] Conectando a {ESP32_WS_URL}...")
            ws_app = websocket.WebSocketApp(
                ESP32_WS_URL,
                on_open=on_ws_open,
                on_close=on_ws_close,
                on_error=on_ws_error,
                on_message=on_ws_message,
            )
            ws_app.run_forever(
                ping_interval=5,
                ping_timeout=3,
                skip_utf8_validation=True,
            )
        except Exception as e:
            print(f"⚠️  [WS] Exceção: {e}")

        print(f"🔄 [WS] Reconectando em {RECONNECT_DELAY}s...")
        time.sleep(RECONNECT_DELAY)


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  BOTÕES GPIO — CALLBACKS                                               ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

speed_index = 1  # Começa em "Normal" (100ms)


def on_button_start(channel):
    print("🟩 [BTN] Start")
    send_cmd("action:start")


def on_button_pause(channel):
    print("⏸️  [BTN] Pause")
    send_cmd("action:pause")


def on_button_restart(channel):
    print("🔁 [BTN] Restart")
    send_cmd("action:restart")


def on_button_speed(channel):
    global speed_index
    speed_index = (speed_index + 1) % len(SPEED_PRESETS)
    name, ms = SPEED_PRESETS[speed_index]
    print(f"⚡ [BTN] Velocidade: {name} ({ms}ms)")
    send_cmd(f"action:speed:{ms}")


def setup_gpio():
    """Configura os 4 botões GPIO com pull-up interno e detecção de borda."""
    GPIO.setmode(GPIO.BCM)
    GPIO.setwarnings(False)

    buttons = {
        PIN_START:   on_button_start,
        PIN_PAUSE:   on_button_pause,
        PIN_RESTART: on_button_restart,
        PIN_SPEED:   on_button_speed,
    }

    for pin, callback in buttons.items():
        GPIO.setup(pin, GPIO.IN, pull_up_down=GPIO.PUD_UP)
        GPIO.add_event_detect(
            pin, GPIO.FALLING,
            callback=callback,
            bouncetime=DEBOUNCE_MS,
        )

    print("🎮 [GPIO] Botões configurados:")
    print(f"    GPIO {PIN_START:2d} → Start")
    print(f"    GPIO {PIN_PAUSE:2d} → Pause")
    print(f"    GPIO {PIN_RESTART:2d} → Restart")
    print(f"    GPIO {PIN_SPEED:2d} → Speed")


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  JOYSTICK — LEITURA CONTÍNUA DO ADC                                    ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

def joystick_thread(adc):
    """
    Loop de leitura do joystick analógico.
    
    O ADC retorna valores 0–255:
      - Centro ≈ 128
      - Eixo X: 0 = esquerda, 255 = direita
      - Eixo Y: 0 = cima,     255 = baixo
    
    Apenas envia comando quando a direção MUDA (evita spam).
    Dead-zone impede leitura acidental na posição de repouso.
    """
    last_dir = None
    print(f"🕹️  [JOY] Joystick ativo (dead-zone={DEAD_ZONE}, poll={int(JOY_POLL_S*1000)}ms)")

    while True:
        try:
            x = adc.read(JOYSTICK_X_CH)
            y = adc.read(JOYSTICK_Y_CH)
        except Exception as e:
            print(f"⚠️  [JOY] Erro leitura ADC: {e}")
            time.sleep(1)
            continue

        # Desvio do centro (128)
        dx = x - 128
        dy = y - 128

        direction = None

        # Prioriza o eixo com maior desvio
        if abs(dx) > abs(dy):
            if dx > DEAD_ZONE:
                direction = "dir:right"
            elif dx < -DEAD_ZONE:
                direction = "dir:left"
        else:
            if dy > DEAD_ZONE:
                direction = "dir:down"
            elif dy < -DEAD_ZONE:
                direction = "dir:up"

        # Só envia se mudou a direção
        if direction and direction != last_dir:
            send_cmd(direction)
            last_dir = direction
        elif direction is None:
            last_dir = None  # Reset quando joystick volta ao centro

        time.sleep(JOY_POLL_S)


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  MAIN                                                                   ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

def signal_handler(sig, frame):
    """Encerra graciosamente com Ctrl+C."""
    print("\n🛑 Encerrando...")
    GPIO.cleanup()
    sys.exit(0)


def main():
    print()
    print("╔═══════════════════════════════════════════════════════════════╗")
    print("║   🐍  Snake Game — Controlador Raspberry Pi + Freenove      ║")
    print("╠═══════════════════════════════════════════════════════════════╣")
    print("║  Joystick  → Direções (cima/baixo/esquerda/direita)         ║")
    print(f"║  GPIO {PIN_START:2d}   → Start                                      ║")
    print(f"║  GPIO {PIN_PAUSE:2d}   → Pause                                      ║")
    print(f"║  GPIO {PIN_RESTART:2d}   → Restart                                    ║")
    print(f"║  GPIO {PIN_SPEED:2d}   → Velocidade (ciclo)                          ║")
    print("╚═══════════════════════════════════════════════════════════════╝")
    print()

    signal.signal(signal.SIGINT, signal_handler)

    # 1) Configura GPIO (botões com interrupt)
    setup_gpio()

    # 2) Inicializa ADC (joystick)
    try:
        adc = ADS7830()
        # Teste rápido de leitura
        test_x = adc.read(JOYSTICK_X_CH)
        test_y = adc.read(JOYSTICK_Y_CH)
        print(f"🕹️  [ADC] ADS7830 detectado! Leitura inicial: X={test_x}, Y={test_y}")
    except Exception as e:
        print(f"❌ [ADC] Falha ao inicializar ADS7830: {e}")
        print("   Verifique: sudo raspi-config → Interface Options → I2C → Enable")
        print("   Diagnóstico: i2cdetect -y 1  (deve mostrar 0x48)")
        GPIO.cleanup()
        sys.exit(1)

    # 3) Inicia thread do joystick
    joy = threading.Thread(target=joystick_thread, args=(adc,), daemon=True)
    joy.start()

    # 4) Inicia thread do WebSocket (auto-reconnect) — roda em loop infinito
    ws_thread = threading.Thread(target=websocket_thread, daemon=True)
    ws_thread.start()

    # Mantém a main thread viva para capturar Ctrl+C
    print("\n✅ Controlador ativo! Pressione Ctrl+C para encerrar.\n")
    while True:
        time.sleep(1)


if __name__ == "__main__":
    try:
        main()
    finally:
        GPIO.cleanup()
