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

import argparse
import time
import threading
import signal
import sys
import subprocess

import RPi.GPIO as GPIO
import smbus2 as smbus
import websocket

# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  CONFIGURAÇÃO                                                           ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

# --- WiFi da ESP32 (Access Point) ------------------------------------------
WIFI_SSID      = "Snake_ESP32_C3"
WIFI_PASSWORD  = "12345678"
ESP32_IP       = "192.168.4.1"

# --- Conexão WebSocket (ESP32 Access Point) --------------------------------
ESP32_WS_URL   = f"ws://{ESP32_IP}:81"
RECONNECT_DELAY = 3       # Segundos entre tentativas de reconexão

# --- Botões GPIO (BCM) → Ações do jogo ------------------------------------
PIN_START   = 16   # Começar jogo
PIN_PAUSE   = 21   # Pausar / retomar
PIN_RESTART = 26   # Reiniciar jogo
PIN_SPEED   = 20   # Alternar velocidade

DEBOUNCE_MS = 200  # Debounce de botões (ms)

# --- Joystick integrado da Freenove Projects Board v1.2 --------------------
I2C_BUS       = 1       # /dev/i2c-1
ADC_ADDRESS   = 0x48    # Endereço I2C do ADS7830 integrado
JOYSTICK_X_CH = 5       # Ligação fixa da placa: eixo X → ADS7830 CH5
JOYSTICK_Y_CH = 6       # Ligação fixa da placa: eixo Y → ADS7830 CH6
JOY_CENTER    = 128     # Centro nominal do ADC de 8 bits
DEAD_ZONE     = 40      # Zona morta central (128 ± 40 → sem movimento)
JOY_POLL_S    = 0.02    # Lê o joystick a cada 20 ms
JOY_REPEAT_S  = 0.10    # Repete uma direção mantida para tolerar perdas/rejeições

# Altere somente se o diagnóstico mostrar algum eixo fisicamente invertido.
JOYSTICK_INVERT_X = False
JOYSTICK_INVERT_Y = False

# --- Velocidades disponíveis (ciclo) ---------------------------------------
SPEED_PRESETS = [
    ("Lento",  200),
    ("Normal", 100),
    ("Rápido",  50),
    ("Turbo",   20),
]

# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  WIFI — CONEXÃO AUTOMÁTICA VIA NMCLI                                   ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

def get_current_ssid():
    """Retorna o SSID da rede WiFi atual, ou None se desconectado."""
    try:
        result = subprocess.run(
            ["iwgetid", "-r"], capture_output=True, text=True, timeout=5
        )
        return result.stdout.strip() or None
    except Exception:
        return None


def ensure_wifi():
    """
    Garante que o Raspberry Pi está conectado ao WiFi da ESP32.
    Estratégia (em ordem):
      1. Já está conectado → pula
      2. Conexão salva existe → nmcli con up
      3. Cria arquivo .nmconnection manualmente (contorna bug do nmcli)
    """
    NM_CONN_PATH = f"/etc/NetworkManager/system-connections/{WIFI_SSID}.nmconnection"

    current = get_current_ssid()
    if current == WIFI_SSID:
        print(f"📶 [WIFI] Já conectado em '{WIFI_SSID}'")
        return True

    print(f"📶 [WIFI] Rede atual: '{current or 'nenhuma'}' → Conectando em '{WIFI_SSID}'...")

    # ── Tentativa 1: ativar conexão já salva ──────────────────────────────
    try:
        result = subprocess.run(
            ["sudo", "nmcli", "con", "up", WIFI_SSID],
            capture_output=True, text=True, timeout=15
        )
        if result.returncode == 0:
            print(f"✅ [WIFI] Conectado em '{WIFI_SSID}'!")
            time.sleep(2)
            return True
    except Exception:
        pass

    # ── Tentativa 2: criar arquivo .nmconnection manualmente ──────────────
    # Contorna o bug "key-mgmt property is missing" do nmcli no RPi OS Bookworm
    print(f"🔧 [WIFI] Criando arquivo de conexão em {NM_CONN_PATH}...")
    try:
        conn_content = f"""[connection]
id={WIFI_SSID}
type=wifi
autoconnect=true
autoconnect-priority=10

[wifi]
ssid={WIFI_SSID}
mode=infrastructure

[wifi-security]
key-mgmt=wpa-psk
psk={WIFI_PASSWORD}

[ipv4]
method=auto

[ipv6]
method=disabled
"""
        # Escreve o arquivo de conexão
        subprocess.run(
            ["sudo", "bash", "-c", f"cat > {NM_CONN_PATH} << 'NMEOF'\n{conn_content}NMEOF"],
            capture_output=True, text=True, timeout=5
        )
        # Permissão obrigatória (600)
        subprocess.run(
            ["sudo", "chmod", "600", NM_CONN_PATH],
            capture_output=True, text=True, timeout=5
        )
        # Recarrega e ativa
        subprocess.run(
            ["sudo", "nmcli", "con", "reload"],
            capture_output=True, text=True, timeout=10
        )
        time.sleep(1)
        result = subprocess.run(
            ["sudo", "nmcli", "con", "up", WIFI_SSID],
            capture_output=True, text=True, timeout=15
        )
        if result.returncode == 0:
            print(f"✅ [WIFI] Conectado em '{WIFI_SSID}'!")
            time.sleep(2)
            return True
        else:
            print(f"⚠️  [WIFI] Falha ao ativar: {result.stderr.strip()}")
    except Exception as e:
        print(f"❌ [WIFI] Erro ao criar conexão: {e}")

    print(f"❌ [WIFI] Não foi possível conectar em '{WIFI_SSID}'.")
    print(f"   Tente manualmente:")
    print(f"   sudo nmcli con reload && sudo nmcli con up {WIFI_SSID}")
    return False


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
        if not 0 <= channel <= 7:
            raise ValueError(f"Canal ADS7830 inválido: {channel}")

        # Mapeamento de canal conforme o datasheet do ADS7830. read_byte_data()
        # envia o comando e faz a leitura na mesma transação SMBus, como na
        # biblioteca ADCDevice oficial usada nos exemplos da Freenove.
        command = 0x84 | (((channel << 2 | channel >> 1) & 0x07) << 4)
        return self.bus.read_byte_data(self.address, command)

    def close(self):
        self.bus.close()


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  WEBSOCKET — CONEXÃO COM A ESP32                                        ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

ws_app = None
ws_connected = False


def send_cmd(cmd, log=True):
    """Envia comando texto ao WebSocket da ESP32 e informa se teve sucesso."""
    global ws_app, ws_connected
    if ws_connected and ws_app and ws_app.sock:
        try:
            ws_app.send(cmd)
            if log:
                print(f"  ⟶  {cmd}")
            return True
        except Exception as e:
            print(f"  ✖  Erro ao enviar '{cmd}': {e}")
    return False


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
# ║  BOTÕES GPIO — POLLING (compatível com Raspberry Pi OS Bookworm)       ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

speed_index = 1  # Começa em "Normal" (100ms)

# Mapa: pino → (nome, função a executar)
BUTTON_ACTIONS = {}


def on_button_start():
    print("🟩 [BTN] Start")
    send_cmd("action:start")


def on_button_pause():
    print("⏸️  [BTN] Pause")
    send_cmd("action:pause")


def on_button_restart():
    print("🔁 [BTN] Restart")
    send_cmd("action:restart")


def on_button_speed():
    global speed_index
    speed_index = (speed_index + 1) % len(SPEED_PRESETS)
    name, ms = SPEED_PRESETS[speed_index]
    print(f"⚡ [BTN] Velocidade: {name} ({ms}ms)")
    send_cmd(f"action:speed:{ms}")


def setup_gpio():
    """Configura os 4 botões GPIO com pull-up interno (polling mode)."""
    GPIO.setmode(GPIO.BCM)
    GPIO.setwarnings(False)

    global BUTTON_ACTIONS
    BUTTON_ACTIONS = {
        PIN_START:   ("Start",   on_button_start),
        PIN_PAUSE:   ("Pause",   on_button_pause),
        PIN_RESTART: ("Restart", on_button_restart),
        PIN_SPEED:   ("Speed",   on_button_speed),
    }

    for pin in BUTTON_ACTIONS:
        GPIO.setup(pin, GPIO.IN, pull_up_down=GPIO.PUD_UP)

    print("🎮 [GPIO] Botões configurados (polling mode):")
    for pin, (name, _) in BUTTON_ACTIONS.items():
        print(f"    GPIO {pin:2d} → {name}")


def buttons_thread():
    """
    Thread de polling dos botões GPIO.
    Usa detecção de transição HIGH→LOW com debounce manual.
    Compatível com todas as versões do Raspberry Pi OS.
    """
    # Estado anterior de cada botão (True = solto, False = pressionado)
    prev_state = {pin: True for pin in BUTTON_ACTIONS}
    debounce_until = {pin: 0.0 for pin in BUTTON_ACTIONS}

    while True:
        now = time.time()
        for pin, (name, action) in BUTTON_ACTIONS.items():
            # Pula se ainda está no período de debounce
            if now < debounce_until[pin]:
                continue

            current = GPIO.input(pin)  # True = solto (pull-up), False = pressionado

            # Detecta transição: solto → pressionado (borda de descida)
            if prev_state[pin] and not current:
                action()
                debounce_until[pin] = now + (DEBOUNCE_MS / 1000.0)

            prev_state[pin] = current

        time.sleep(0.02)  # Poll a cada 20ms (responsivo sem gastar CPU)


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  JOYSTICK — LEITURA CONTÍNUA DO ADC                                    ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

def calibrate_joystick(adc, sample_count=25):
    """Mede o centro do joystick sem aceitar uma calibração fora do repouso."""
    print("🕹️  [JOY] Deixe o joystick solto para calibrar...")
    time.sleep(0.5)

    x_samples = []
    y_samples = []
    for _ in range(sample_count):
        x_samples.append(adc.read(JOYSTICK_X_CH))
        y_samples.append(adc.read(JOYSTICK_Y_CH))
        time.sleep(0.01)

    measured_x = round(sum(x_samples) / len(x_samples))
    measured_y = round(sum(y_samples) / len(y_samples))
    stable_x = max(x_samples) - min(x_samples) <= 20
    stable_y = max(y_samples) - min(y_samples) <= 20

    # Se o manche estava inclinado durante a partida, usar o centro nominal é
    # mais seguro do que transformar uma extremidade em novo ponto central.
    center_x = measured_x if stable_x and abs(measured_x - JOY_CENTER) <= 30 else JOY_CENTER
    center_y = measured_y if stable_y and abs(measured_y - JOY_CENTER) <= 30 else JOY_CENTER

    if center_x != measured_x or center_y != measured_y:
        print(
            f"⚠️  [JOY] Calibração instável/fora do centro "
            f"(X={measured_x}, Y={measured_y}); usando X={center_x}, Y={center_y}."
        )
    else:
        print(f"✅ [JOY] Centro calibrado: X={center_x}, Y={center_y}")

    return center_x, center_y


def joystick_direction(x, y, center_x=JOY_CENTER, center_y=JOY_CENTER):
    """Converte as leituras da Freenove em um comando direcional ou None."""
    dx = x - center_x
    dy = y - center_y

    if JOYSTICK_INVERT_X:
        dx = -dx
    if JOYSTICK_INVERT_Y:
        dy = -dy

    # A placa Freenove fornece X alto para esquerda e Y alto para cima.
    # Em diagonais, usa o eixo com maior deslocamento para emitir um só comando.
    if abs(dx) > abs(dy):
        if dx > DEAD_ZONE:
            return "dir:left"
        if dx < -DEAD_ZONE:
            return "dir:right"
    else:
        if dy > DEAD_ZONE:
            return "dir:up"
        if dy < -DEAD_ZONE:
            return "dir:down"

    return None


def joystick_thread(adc, center_x, center_y):
    """Lê o joystick continuamente e envia direções para a ESP32."""
    last_dir = None
    last_send_time = 0.0
    print(f"🕹️  [JOY] Joystick ativo (dead-zone={DEAD_ZONE}, poll={int(JOY_POLL_S*1000)}ms)")

    while True:
        try:
            x = adc.read(JOYSTICK_X_CH)
            y = adc.read(JOYSTICK_Y_CH)
        except Exception as e:
            print(f"⚠️  [JOY] Erro leitura ADC: {e}")
            time.sleep(1)
            continue

        direction = joystick_direction(x, y, center_x, center_y)
        now = time.monotonic()

        # Envia imediatamente ao mudar e repete discretamente se o manche ficar
        # inclinado. Isso também recupera um comando feito antes do WebSocket abrir.
        if direction:
            direction_changed = direction != last_dir
            if direction_changed or now - last_send_time >= JOY_REPEAT_S:
                if send_cmd(direction, log=direction_changed):
                    last_dir = direction
                    last_send_time = now
        else:
            last_dir = None
            last_send_time = 0.0

        time.sleep(JOY_POLL_S)


def run_joystick_test(adc):
    """Mostra leituras e direções sem precisar do ESP32 ou do Wi-Fi."""
    center_x, center_y = calibrate_joystick(adc)
    print("🧪 [JOY] Mova o joystick em todas as direções; Ctrl+C encerra.")
    print("   Esperado: centro ≈128 e extremos próximos de 0/255.")

    try:
        while True:
            x = adc.read(JOYSTICK_X_CH)
            y = adc.read(JOYSTICK_Y_CH)
            direction = joystick_direction(x, y, center_x, center_y)
            label = direction[4:] if direction else "center"
            print(f"\r   X(CH5)={x:3d}  Y(CH6)={y:3d}  → {label:<6}", end="", flush=True)
            time.sleep(0.10)
    except KeyboardInterrupt:
        print("\n🧪 [JOY] Teste encerrado.")


# ╔═══════════════════════════════════════════════════════════════════════════╗
# ║  MAIN                                                                   ║
# ╚═══════════════════════════════════════════════════════════════════════════╝

def signal_handler(sig, frame):
    """Encerra graciosamente com Ctrl+C."""
    print("\n🛑 Encerrando...")
    GPIO.cleanup()
    sys.exit(0)


def parse_args():
    parser = argparse.ArgumentParser(
        description="Controle físico do Snake com Raspberry Pi e Freenove Projects Board."
    )
    parser.add_argument(
        "--joystick-test",
        action="store_true",
        help="exibe X/Y e a direção sem conectar ao ESP32",
    )
    return parser.parse_args()


def main():
    args = parse_args()

    # Diagnóstico isolado: não configura Wi-Fi, WebSocket nem botões.
    if args.joystick_test:
        adc = None
        try:
            adc = ADS7830()
            print(
                f"🕹️  [ADC] ADS7830 em 0x{ADC_ADDRESS:02X}; "
                f"Freenove X=CH{JOYSTICK_X_CH}, Y=CH{JOYSTICK_Y_CH}"
            )
            run_joystick_test(adc)
        except OSError as e:
            print(f"❌ [ADC] Não foi possível ler o ADS7830: {e}")
            print("   Execute: i2cdetect -y 1  (deve mostrar 48)")
            print("   Se não mostrar, habilite I2C no raspi-config e reinicie.")
            sys.exit(1)
        finally:
            if adc is not None:
                adc.close()
        return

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

    # 0) Conecta ao WiFi da ESP32 (se necessário)
    if not ensure_wifi():
        print("⚠️  Continuando sem WiFi — o WebSocket tentará reconectar automaticamente.")
        print()

    # 1) Configura GPIO (botões com polling)
    setup_gpio()

    # 2) Inicializa ADC e calibra o joystick integrado.
    adc = None
    try:
        adc = ADS7830()
        test_x = adc.read(JOYSTICK_X_CH)
        test_y = adc.read(JOYSTICK_Y_CH)
        print(
            f"🕹️  [ADC] ADS7830 detectado em 0x{ADC_ADDRESS:02X}: "
            f"X(CH{JOYSTICK_X_CH})={test_x}, Y(CH{JOYSTICK_Y_CH})={test_y}"
        )
        center_x, center_y = calibrate_joystick(adc)
    except OSError as e:
        print(f"❌ [ADC] Falha ao ler ADS7830: {e}")
        print("   Verifique: sudo raspi-config → Interface Options → I2C → Enable")
        print("   Diagnóstico: i2cdetect -y 1  (deve mostrar 0x48)")
        if adc is not None:
            adc.close()
        GPIO.cleanup()
        sys.exit(1)

    # 3) Abre primeiro o WebSocket; as entradas aguardam/repetem até conectar.
    ws_thread = threading.Thread(target=websocket_thread, daemon=True)
    ws_thread.start()

    # 4) Inicia thread de polling dos botões.
    btn_thread = threading.Thread(target=buttons_thread, daemon=True)
    btn_thread.start()

    # 5) Inicia leitura do joystick.
    joy = threading.Thread(
        target=joystick_thread,
        args=(adc, center_x, center_y),
        daemon=True,
    )
    joy.start()

    # Mantém a main thread viva para capturar Ctrl+C
    print("\n✅ Controlador ativo! Pressione Ctrl+C para encerrar.\n")
    try:
        while True:
            time.sleep(1)
    finally:
        adc.close()


if __name__ == "__main__":
    try:
        main()
    finally:
        GPIO.cleanup()
