#!/bin/bash
# ═══════════════════════════════════════════════════════════════════════════
#  Configura o Raspberry Pi para conectar automaticamente ao WiFi da ESP32
#  Execute com: sudo bash setup_wifi.sh
# ═══════════════════════════════════════════════════════════════════════════

set -e

SSID="Snake_ESP32_C3"
PASSWORD="12345678"
WPA_CONF="/etc/wpa_supplicant/wpa_supplicant.conf"

echo "═══════════════════════════════════════════════════════"
echo "  🐍 Setup WiFi — Snake ESP32 Controller"
echo "═══════════════════════════════════════════════════════"
echo ""

# Verifica se está rodando como root
if [ "$EUID" -ne 0 ]; then
    echo "❌ Execute como root: sudo bash setup_wifi.sh"
    exit 1
fi

# Backup do arquivo original
if [ -f "$WPA_CONF" ]; then
    cp "$WPA_CONF" "${WPA_CONF}.backup.$(date +%Y%m%d_%H%M%S)"
    echo "📋 Backup salvo em ${WPA_CONF}.backup.*"
fi

# Verifica se já existe a rede configurada
if grep -q "$SSID" "$WPA_CONF" 2>/dev/null; then
    echo "⚠️  Rede '$SSID' já está configurada em $WPA_CONF"
    echo "   Pulando configuração WiFi."
else
    # Adiciona a rede da ESP32
    cat >> "$WPA_CONF" << EOF

# Snake Game ESP32 — Access Point
network={
    ssid="$SSID"
    psk="$PASSWORD"
    key_mgmt=WPA-PSK
    priority=10
}
EOF
    echo "✅ Rede '$SSID' adicionada a $WPA_CONF"
fi

# Habilita I2C (necessário para o ADC ADS7830)
echo ""
echo "── Verificando I2C ──────────────────────────────────"
if ! lsmod | grep -q i2c_dev; then
    echo "🔧 Habilitando I2C..."
    raspi-config nonint do_i2c 0
    echo "✅ I2C habilitado!"
else
    echo "✅ I2C já está habilitado."
fi

# Instala dependências Python
echo ""
echo "── Instalando dependências Python ───────────────────"
pip3 install --break-system-packages RPi.GPIO smbus2 websocket-client 2>/dev/null || \
pip3 install RPi.GPIO smbus2 websocket-client

echo ""
echo "── Reiniciando WiFi ─────────────────────────────────"
wpa_cli -i wlan0 reconfigure 2>/dev/null || true
echo "🔄 WiFi reconfigurado. Aguardando conexão..."
sleep 5

# Testa conectividade
echo ""
echo "── Teste de conectividade ───────────────────────────"
if ping -c 2 -W 3 192.168.4.1 > /dev/null 2>&1; then
    echo "✅ Conectado à ESP32 (192.168.4.1)!"
else
    echo "⚠️  Não foi possível alcançar 192.168.4.1"
    echo "   Verifique se a ESP32 está ligada e o jogo Snake rodando."
    echo "   Tente: sudo wpa_cli -i wlan0 reconfigure"
fi

echo ""
echo "═══════════════════════════════════════════════════════"
echo "  ✅ Setup concluído!"
echo ""
echo "  Para testar o ADC:"
echo "    i2cdetect -y 1    (deve mostrar 0x48)"
echo ""
echo "  Para iniciar o controlador:"
echo "    python3 rpi_controller.py"
echo "═══════════════════════════════════════════════════════"
