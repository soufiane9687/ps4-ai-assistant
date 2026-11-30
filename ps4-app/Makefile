# PS4 AI Assistant - Makefile for OpenOrbis PS4 Toolchain
# 
# Requisitos:
# - OpenOrbis PS4 Toolchain instalado
# - Variable de entorno OPENORBIS apuntando al toolchain (ej: C:/OpenOrbis)
# - SDL2, SDL2_ttf, freetype, libpng compilados para PS4 (via PacBrew o manual)

# ============================================================================
# CONFIGURACION
# ============================================================================

# Directorio del toolchain OpenOrbis (ajustar segun instalacion)
ifeq ($(OPENORBIS),)
  $(error OPENORBIS environment variable not set. Set it to your OpenOrbis toolchain path, e.g. C:/OpenOrbis)
endif

# Prefijo de instalacion del toolchain
PREFIX = $(OPENORBIS)/usr

# Compilador y herramientas
CC = $(PREFIX)/bin/clang
CXX = $(PREFIX)/bin/clang++
AR = $(PREFIX)/bin/llvm-ar
OBJCOPY = $(PREFIX)/bin/llvm-objcopy
STRIP = $(PREFIX)/bin/llvm-strip

# Herramientas de empaquetado PKG
CREATE_EBOOT = $(PREFIX)/bin/create-eboot
CREATE_GP4 = $(PREFIX)/bin/create-gp4
ORBIS_PUB_GEN = $(PREFIX)/bin/orbis-pub-gen
ORBIS_PUB_CMD = $(PREFIX)/bin/orbis-pub-cmd

# Directorios
SRC_DIR = source
INC_DIR = include
BUILD_DIR = build
ASSETS_DIR = assets
SCE_SYS_DIR = sce_sys

# Target
TARGET = ps4-ai-assistant
TITLE_ID = AIAS00001
CONTENT_ID = UP0001-$(TITLE_ID)_00-PS4AIASST0000000

# ============================================================================
# FLAGS
# ============================================================================

# Flags basicos PS4
CFLAGS = -target x86_64-scei-ps4 \
         -fPIC \
         -O2 \
         -pipe \
         -Wall \
         -Wextra \
         -Wno-unused-parameter \
         -Wno-missing-field-initializers \
         -D__PS4__ \
         -DORBIS \
         -DDEBUG=1

# Includes
CFLAGS += -I$(INC_DIR) \
          -I$(PREFIX)/include \
          -I$(PREFIX)/include/SDL2 \
          -I$(PREFIX)/include/freetype2

# Librerias a linkar (orden importa!)
LIBS = -lSDL2 \
       -lSDL2_ttf \
       -lfreetype \
       -lpng \
       -lz \
       -lSceNet_stub \
       -lSceNetCtl_stub \
       -lScePad_stub \
       -lSceVideoOut_stub \
       -lSceSysmodule_stub \
       -lSceSystemService_stub \
       -lSceLibcInternal_stub \
       -lkernel_stub \
       -lpthread \
       -lm \
       -lc

# Linker flags
LDFLAGS = -L$(PREFIX)/lib \
          -Wl,--allow-shlib-undefined \
          -Wl,-O1 \
          -Wl,--as-needed

# Flags para create-eboot
EBOOT_FLAGS = --title="PS4 AI Assistant" \
              --title-id=$(TITLE_ID) \
              --content-id=$(CONTENT_ID) \
              --version="01.00" \
              --app-ver="01.00" \
              --category=game \
              --parental-level=1

# ============================================================================
# ARCHIVOS
# ============================================================================

SOURCES = $(wildcard $(SRC_DIR)/*.c)
OBJECTS = $(SOURCES:$(SRC_DIR)/%.c=$(BUILD_DIR)/%.o)

ELF = $(BUILD_DIR)/$(TARGET).elf
SELF = $(BUILD_DIR)/$(TARGET).self
EBOOT = $(BUILD_DIR)/eboot.bin
GP4 = $(BUILD_DIR)/$(TARGET).gp4
PKG = $(BUILD_DIR)/$(TITLE_ID).pkg

# ============================================================================
# REGLAS
# ============================================================================

.PHONY: all clean elf self eboot gp4 pkg install run debug

all: pkg

# Compilar objetos
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

# Linkar ELF
$(ELF): $(OBJECTS)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LIBS)

# ELF -> SELF (firmado fake para homebrew)
$(SELF): $(ELF)
	$(CREATE_EBOOT) $(EBOOT_FLAGS) $< $@

# SELF -> EBOOT.BIN (para PKG)
$(EBOOT): $(SELF)
	cp $< $@

# Generar GP4 (project file para orbis-pub-gen)
$(GP4): $(EBOOT) $(SCE_SYS_DIR)/param.sfo
	$(CREATE_GP4) --title-id=$(TITLE_ID) \
	              --content-id=$(CONTENT_ID) \
	              --eboot=$(EBOOT) \
	              --param=$(SCE_SYS_DIR)/param.sfo \
	              --output=$@ \
	              --volume="PS4 AI Assistant"

# Generar PKG final
$(PKG): $(GP4)
	$(ORBIS_PUB_GEN) $< $(BUILD_DIR)/$(TITLE_ID).pkg

# Targets de conveniencia
elf: $(ELF)
self: $(SELF)
eboot: $(EBOOT)
gp4: $(GP4)
pkg: $(PKG)

# Limpiar
clean:
	rm -rf $(BUILD_DIR)

# Instalar en PS4 via GoldHEN Remote Package Installer
# Requiere: IP de la PS4 en variable PS4_IP
install: pkg
	@if [ -z "$(PS4_IP)" ]; then \
		echo "Error: PS4_IP not set. Usage: make install PS4_IP=192.168.1.xxx"; \
		exit 1; \
	fi
	curl -X POST "http://$(PS4_IP):12800/install" \
	     -F "file=@$(PKG)" \
	     -H "Content-Type: multipart/form-data"

# Copiar PKG a USB para instalacion manual
usb: pkg
	@if [ -z "$(USB_PATH)" ]; then \
		echo "Usage: make usb USB_PATH=/path/to/usb"; \
		exit 1; \
	fi
	mkdir -p $(USB_PATH)/PS4/PKG
	cp $(PKG) $(USB_PATH)/PS4/PKG/
	echo "PKG copied to $(USB_PATH)/PS4/PKG/"

# Debug info
debug:
	@echo "OPENORBIS = $(OPENORBIS)"
	@echo "PREFIX = $(PREFIX)"
	@echo "CC = $(CC)"
	@echo "TARGET = $(TARGET)"
	@echo "TITLE_ID = $(TITLE_ID)"
	@echo "SOURCES = $(SOURCES)"
	@echo "OBJECTS = $(OBJECTS)"

# Verificar toolchain
check-toolchain:
	@echo "Checking toolchain..."
	@$(CC) --version
	@echo "CREATE_EBOOT: $(CREATE_EBOOT)"
	@$(CREATE_EBOOT) --version 2>/dev/null || echo "create-eboot not found in PATH"
	@echo "CREATE_GP4: $(CREATE_GP4)"
	@$(CREATE_GP4) --version 2>/dev/null || echo "create-gp4 not found in PATH"