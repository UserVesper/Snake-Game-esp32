# 🐍 Snake Game — Controlador Raspberry Pi 3

Controlador físico para o Snake Game rodando na ESP32-C3.  
Usa a **Freenove Projects Board v1.2** com joystick analógico e botões GPIO.

## 🔌 Hardware

| Componente | Conexão | Função |
|------------|---------|--------|
| **Joystick** (eixo X) | ADS7830 CH5 (I2C) | Esquerda / Direita |
| **Joystick** (eixo Y) | ADS7830 CH6 (I2C) | Cima / Baixo |
| **Botão 1** | GPIO 16 | Start (começar jogo) |
| **Botão 2** | GPIO 21 | Pause (pausar / retomar) |
| **Botão 3** | GPIO 26 | Restart (reiniciar jogo) |
| **Botão 4** | GPIO 20 | Speed (ciclo: Lento → Normal → Rápido → Turbo) |

## ⚡ Setup Rápido

### 1. Configurar WiFi + I2C + Dependências (uma única vez)

**Opção A — Script automático:**

```bash
cd raspberry/
sudo bash setup_wifi.sh
```

Esse script:
- Configura o Raspberry Pi para conectar na rede `Snake_ESP32_C3`
- Habilita a interface I2C (necessária para o ADC do joystick)
- Instala as dependências Python (`RPi.GPIO`, `smbus2`, `websocket-client`)

**Opção B — Configuração manual do WiFi (se o script falhar):**

> ⚠️ O script `rpi_controller.py` tenta conectar automaticamente ao WiFi da ESP32 ao iniciar. Se falhar, use os comandos abaixo manualmente.

```bash
# Cria o arquivo de conexão (contorna bug do nmcli no RPi OS Bookworm)
sudo bash -c 'cat > /etc/NetworkManager/system-connections/Snake_ESP32_C3.nmconnection << EOF
[connection]
id=Snake_ESP32_C3
type=wifi
autoconnect=true
autoconnect-priority=10

[wifi]
ssid=Snake_ESP32_C3
mode=infrastructure

[wifi-security]
key-mgmt=wpa-psk
psk=12345678

[ipv4]
method=auto

[ipv6]
method=disabled
EOF'

# Permissão obrigatória
sudo chmod 600 /etc/NetworkManager/system-connections/Snake_ESP32_C3.nmconnection

# Recarrega e ativa
sudo nmcli con reload
sudo nmcli con up Snake_ESP32_C3
```

**Diagnóstico — Verificar conexão WiFi:**

```bash
# Em qual rede o Raspberry Pi está conectado?
iwgetid

# Consegue alcançar a ESP32?
ping -c 3 192.168.4.1
```

- Se `iwgetid` mostrar `Snake_ESP32_C3` e o ping responder → WiFi OK ✅
- Se o ping falhar → o Raspberry Pi não está na rede da ESP32

### 2. Verificar o ADC

```bash
i2cdetect -y 1
```

Deve mostrar o endereço `0x48` (ADS7830).

Com o joystick solto, teste as leituras antes de abrir o jogo:

```bash
sudo python3 rpi_controller.py --joystick-test
```

O centro deve ficar próximo de `128`. Ao mover o joystick, os canais `CH5` e
`CH6` devem se aproximar de `0` ou `255`, e o terminal deve indicar `left`,
`right`, `up` ou `down`. Esse teste não precisa do ESP32 nem do Wi-Fi.

### 3. Executar o Controlador

```bash
sudo python3 rpi_controller.py
```

> Precisa de `sudo` para acesso aos GPIOs. Deixe o joystick solto durante a
> calibração inicial. O terminal deve mostrar `🟢 [WS] Conectado à ESP32!`.
> Se ficar em loop `🔄 Reconectando...`, verifique o Wi-Fi com os comandos acima.

## 🎮 Como Funciona

```
┌──────────────────────┐         WiFi (AP)         ┌──────────────┐
│   Raspberry Pi 3     │ ◄─────────────────────────►│   ESP32-C3   │
│   + Freenove Board   │     WebSocket :81          │  Snake Game  │
│                      │     (texto: dir:up, etc.)  │   Server     │
│  [Joystick] → ADC    │                            │              │
│  [Botões]  → GPIO    │                            │  [Display]   │
└──────────────────────┘                            └──────────────┘
```

1. A ESP32 cria uma rede WiFi (`Snake_ESP32_C3`)
2. O Raspberry Pi conecta nessa rede
3. O script abre uma conexão WebSocket para `ws://192.168.4.1:81`
4. Leituras do joystick e botões são convertidas em comandos texto (`dir:up`, `action:start`, etc.)
5. Os comandos são enviados via WebSocket — o mesmo protocolo usado pelo browser

## 🔧 Personalização

Edite as constantes no início de `rpi_controller.py`:

| Constante | Padrão | Descrição |
|-----------|--------|-----------|
| `DEAD_ZONE` | 40 | Zona morta do joystick (↑ = menos sensível) |
| `JOY_POLL_S` | 0.02 | Intervalo de leitura do joystick (segundos) |
| `JOYSTICK_INVERT_X/Y` | `False` | Inverte um eixo caso a orientação física seja diferente |
| `DEBOUNCE_MS` | 200 | Debounce dos botões (ms) |
| `SPEED_PRESETS` | 200/100/50/20 | Velocidades do ciclo (ms por step) |

## 🐛 Troubleshooting

| Problema | Solução |
|----------|---------|
| `i2cdetect` não mostra `0x48` | `sudo raspi-config` → Interface Options → I2C → Enable |
| ADC aparece, mas o joystick não muda | Use `--joystick-test`; o joystick integrado deve variar em CH5/CH6, não CH0/CH1 |
| Direções estão invertidas | Confirme no teste e altere somente `JOYSTICK_INVERT_X` ou `JOYSTICK_INVERT_Y` para `True` |
| Erro `ConnectionRefused` no WebSocket | Verifique se a ESP32 está ligada e o WiFi ativo |
| Joystick "pula" direções | Aumente `DEAD_ZONE` (ex: 50 ou 60) |
| Botão não responde | Verifique a fiação e aumente `DEBOUNCE_MS` |
| `ModuleNotFoundError: smbus2` | `pip3 install smbus2` |

## 📝 Protocolo WebSocket (referência)

| Comando | Ação |
|---------|------|
| `dir:up` / `dir:down` / `dir:left` / `dir:right` | Muda direção da cobra |
| `action:start` | Inicia o jogo |
| `action:pause` | Pausa / retoma |
| `action:restart` | Reinicia o jogo |
| `action:speed:N` | Define velocidade (N = 5 a 500 ms) |
| `action:toggle_ai` | Liga/desliga modo IA |
| `action:toggle_reverse` | Liga/desliga modo reverso |
| `sync` | Solicita re-sync do estado completo |

## Observações da Freenove Projects Board

- Mantenha o `Power Switch` da placa em `ON`.
- O joystick integrado já está ligado ao ADS7830; não precisa de jumpers extras.
- CH0 e CH1 pertencem a outros sensores da placa. O joystick usa exclusivamente
  CH5 para X e CH6 para Y.
- Durante o primeiro teste do jogo, deixe o modo IA desligado. A cobra começa
  indo para a direita, portanto um comando imediato para a esquerda é rejeitado
  pelo firmware para impedir uma inversão de 180 graus.
