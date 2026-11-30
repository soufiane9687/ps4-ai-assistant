# PS4 AI Assistant - Guía de Compilación e Instalación

## Requisitos Previos

### 1. PC de Desarrollo (Windows/Linux/macOS)
- Python 3.8+ (para el servidor backend)
- Git
- Conexión a internet para descargar dependencias

### 2. PS4
- Firmware 14.00 (o compatible con GoldHEN)
- GoldHEN instalado y funcionando
- Red local conectada (misma LAN que el PC)

---

## Parte 1: Servidor Backend (PC)

### 1.1 Instalar dependencias Python
```bash
cd server
pip install -r requirements.txt
```

### 1.2 Configurar el servidor
Copia `.env.example` a `.env` y edita según tu proveedor LLM:

**Opción A: Ollama (Local, gratis, sin API key)**
```bash
# Instalar Ollama: https://ollama.com/download/windows
# Luego:
ollama pull llama3.1:8b
ollama serve

# En .env:
LLM_PROVIDER=ollama
OLLAMA_BASE_URL=http://localhost:11434
OLLAMA_MODEL=llama3.1:8b
```

**Opción B: Anthropic (Claude)**
```bash
# En .env:
LLM_PROVIDER=anthropic
ANTHROPIC_API_KEY=sk-ant-tu-key-aqui
ANTHROPIC_MODEL=claude-3-5-sonnet-20241022
```

**Opción C: OpenAI**
```bash
# En .env:
LLM_PROVIDER=openai
OPENAI_API_KEY=sk-tu-key-aqui
OPENAI_MODEL=gpt-4o-mini
```

### 1.3 Ejecutar servidor
```bash
python main.py
```
El servidor escuchará en `0.0.0.0:8080`. Verifica con:
```bash
curl http://localhost:8080/health
# {"status":"ok","llm_provider":"ollama"}

curl -X POST http://localhost:8080/chat \
  -H "Content-Type: application/json" \
  -d '{"message":"hola"}'
```

**Apunta la IP de tu PC en la LAN** (ej: `192.168.1.100`). La necesitarás para la app PS4.

---

## Parte 2: Toolchain OpenOrbis (PC)

### 2.1 Instalar OpenOrbis PS4 Toolchain

**Windows (recomendado):**
1. Descarga el release más reciente de: https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases
2. Extrae a `C:\OpenOrbis` (o donde prefieras)
3. Agrega `C:\OpenOrbis\usr\bin` al PATH del sistema
4. Define variable de entorno `OPENORBIS=C:\OpenOrbis`

**Linux/macOS:**
```bash
# Via PacBrew (recomendado)
pacbrew install openorbis-toolchain

# O manual desde releases de GitHub
export OPENORBIS=/opt/openorbis
export PATH=$OPENORBIS/usr/bin:$PATH
```

### 2.2 Verificar instalación
```bash
clang --version
# Debe mostrar: clang version XX.X.X (target: x86_64-scei-ps4)

create-eboot --version
create-gp4 --version
orbis-pub-gen --version
```

### 2.3 Instalar librerías PS4 (SDL2, SDL2_ttf, freetype, libpng)

**Opción A: PacBrew (más fácil, Linux/macOS/WSL)**
```bash
pacbrew install sdl2 sdl2_ttf freetype libpng zlib
```

**Opción B: Compilar manualmente (Windows)**
Descarga los binarios precompilados para PS4 de:
- https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases (assets)
- O compila con vcpkg/triplet ps4

Coloca los `.a` y headers en:
```
C:\OpenOrbis\usr\lib\
C:\OpenOrbis\usr\include\
C:\OpenOrbis\usr\include\SDL2\
C:\OpenOrbis\usr\include\freetype2\
```

---

## Parte 3: Compilar App PS4

### 3.1 Obtener fuente TTF
La app necesita una fuente TrueType. Descarga **Roboto** o **Noto Sans**:
```bash
# En ps4-app/assets/
mkdir -p ps4-app/assets
# Descargar Roboto-Regular.ttf a ps4-app/assets/
# https://github.com/googlefonts/roboto/raw/main/src/hints/Roboto-Regular.ttf
```

### 3.2 Configurar IP del servidor
Edita `ps4-app/source/ui.c` línea ~80:
```c
network_config_t config = {
    .server_ip = "192.168.1.100",  // <-- CAMBIA A LA IP DE TU PC
    .server_port = 8080,
    .timeout_ms = 30000
};
```

### 3.3 Compilar
```bash
cd ps4-app
make check-toolchain  # Verifica toolchain
make pkg              # Genera el PKG final
```

El PKG resultará en: `ps4-app/build/AIAS00001.pkg`

### 3.4 Opciones de Makefile
```bash
make clean            # Limpia build
make pkg              # Compila todo y genera PKG
make usb USB_PATH=/mnt/d  # Copia PKG a USB para instalar manual
make install PS4_IP=192.168.1.xxx  # Instala directo via GoldHEN RPI
```

---

## Parte 4: Instalar en PS4

### 4.1 Via USB (recomendado)
1. Formatea USB como exFAT o FAT32
2. Crea carpeta: `PS4/PKG/` en la raíz del USB
3. Copia `AIAS00001.pkg` ahí
4. En PS4: Ajustes > Depuración > Instalador de paquetes > USB

### 4.2 Via GoldHEN Remote Package Installer (RPI)
1. En PC con el PKG:
   ```bash
   make install PS4_IP=192.168.1.50
   ```
   (Requiere GoldHEN con RPI habilitado en puerto 12800)

2. O manual: Abre navegador PS4 -> `http://IP_DE_TU_PS4:12800` -> sube el PKG

---

## Parte 5: Usar la App

1. Inicia GoldHEN en PS4
2. Abre "PS4 AI Assistant" desde el menú principal
3. **Controles:**
   - **D-pad**: Navegar teclado
   - **X (Cross)**: Seleccionar tecla
   - **Círculo**: Borrar carácter
   - **Triángulo**: Cambiar a símbolos/números
   - **L1**: Toggle mayúsculas (Caps Lock)
   - **R1**: Enviar mensaje (Enter)
   - **Square**: Espacio
   - **Options**: Cancelar
   - **L2/R2**: Scroll historial chat

4. Escribe tu mensaje y pulsa **R1** para enviar
5. La respuesta de la IA aparecerá en el chat
6. Barra superior muestra: Temperatura CPU + Espacio en disco

---

## Solución de Problemas

| Problema | Solución |
|----------|----------|
| `clang: not found` | Verifica `OPENORBIS` y PATH |
| `SDL2 not found` | Instala librerías PS4 (Parte 2.3) |
| `create-eboot: not found` | Toolchain incompleto, reinstala |
| App crashea al abrir | Revisa `param.sfo` y Title ID único |
| Sin conexión al servidor | Verifica IP en `ui.c`, firewall PC, misma LAN |
| Error 500 del servidor | Ollama no corriendo o API key inválida |
| Fuente no carga | Verifica `Roboto-Regular.ttf` en `assets/` |
| PKG no instala | Title ID duplicado, cambia en Makefile y param.sfo |

---

## Estructura Final del Proyecto

```
ps4-ai-assistant/
├── server/                 # Backend Python
│   ├── main.py            # FastAPI server
│   ├── llm_client.py      # Cliente LLM (Anthropic/OpenAI/Ollama)
│   ├── config.py          # Configuración via .env
│   ├── requirements.txt
│   ├── .env.example
│   └── .env               # TU CONFIG (no commitear)
│
├── ps4-app/               # Homebrew PS4
│   ├── Makefile
│   ├── source/
│   │   ├── main.c         # Entry point
│   │   ├── ui.c/h         # SDL2 UI + chat + keyboard render
│   │   ├── keyboard.c/h   # Teclado virtual DualShock 4
│   │   ├── network.c/h    # HTTP client con libSceNet
│   │   ├── sysinfo.c/h    # Temperatura + disco
│   │   └── json.c/h       # Parser JSON mínimo
│   ├── include/
│   │   └── common.h       # Tipos y macros compartidas
│   ├── assets/
│   │   └── Roboto-Regular.ttf  # Fuente (añadir manual)
│   ├── sce_sys/
│   │   └── param.sfo      # Metadatos PKG
│   └── build/             # Generado al compilar
│
└── BUILD_GUIDE.md         # Esta guía
```

---

## Próximos Pasos / Mejoras

- [ ] Configuración de IP del servidor desde UI (settings)
- [ ] Historial persistente (guardar en /data)
- [ ] Soporte para voz (STT/TTS)
- [ ] Múltiples conversaciones
- [ ] Temas de color personalizables
- [ ] Auto-detección de IP del servidor (mDNS/broadcast)

---

## Licencia

Proyecto educativo homebrew. Código propio + OpenOrbis SDK (MIT/BSD).
Respeta los términos de uso de las APIs de IA que utilices.