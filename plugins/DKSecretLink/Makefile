#!/usr/bin/make -f
# DK Secret Link - build via DPF

NAME = DKSecretLink

DPF_PATH = ../../vendor/DPF
DPF_BUILD_DIR = ../../build
DPF_TARGET_DIR = ../../bin

# Inclui a base antes pra saber a plataforma (MACOS/WINDOWS) a tempo de
# montar FILES_UI; o Makefile.plugins.mk inclui de novo, mas a base tem
# protecao contra inclusao dupla.
include $(DPF_PATH)/Makefile.base.mk

FILES_DSP = \
	DKSecretLinkPlugin.cpp

FILES_UI = \
	DKSecretLinkUI.cpp

ifeq ($(MACOS),true)
# Camada Cocoa: NSTextField nativo da barrinha, arrasto, Finder, pasteboard.
# A regra %.mm.o do DPF compila com -ObjC++.
FILES_UI += DKSecretLinkMac.mm
endif

include $(DPF_PATH)/Makefile.plugins.mk

# textos PT-BR em UTF-8 no codigo-fonte (NanoVG e conversoes Win32 esperam UTF-8)
BUILD_CXX_FLAGS += -finput-charset=UTF-8 -fexec-charset=UTF-8

ifeq ($(WINDOWS),true)
# OLE drag-and-drop (ole32), Explorer/clipboard (shell32/user32 ja vem do DGL)
EXTRA_LIBS += -lole32 -lshell32 -luuid
endif

ifeq ($(MACOS),true)
# O DGL ja linka -framework Cocoa -framework CoreVideo (Makefile.base.mk);
# repete aqui porque a camada Mac usa Cocoa direto, nao so via DGL.
EXTRA_LIBS += -framework Cocoa
endif

TARGETS += vst3

ifeq ($(MACOS),true)
# Bonus pra Logic/GarageBand; no FL do Mac o formato principal e o VST3.
TARGETS += au
endif

all: $(TARGETS)

ifeq ($(MACOS),true)
# Fallback dos arquivos de bundle: o DPF vendorizado aqui veio sem
# utils/plugin.bundle (templates de Info.plist/PkgInfo), e sem eles o
# make vst3/au quebra no Mac. Estas regras padrao so sao usadas se as
# do DPF nao puderem (pre-requisito ausente); com o DPF completo, as
# dele vencem. O Info.plist do .component (AU) tem regra explicita do
# DPF (gerado pelo export) e nao passa por aqui.
$(TARGET_DIR)/%/Contents/Info.plist:
	-@mkdir -p $(shell dirname $@)
	@printf '%s\n' \
		'<?xml version="1.0" encoding="UTF-8"?>' \
		'<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">' \
		'<plist version="1.0"><dict>' \
		'<key>CFBundleDevelopmentRegion</key><string>en</string>' \
		'<key>CFBundleExecutable</key><string>$(NAME)</string>' \
		'<key>CFBundleIdentifier</key><string>com.dkmixx.dksecretlink</string>' \
		'<key>CFBundleInfoDictionaryVersion</key><string>6.0</string>' \
		'<key>CFBundleName</key><string>$(NAME)</string>' \
		'<key>CFBundlePackageType</key><string>BNDL</string>' \
		'<key>CFBundleShortVersionString</key><string>1.0</string>' \
		'<key>CFBundleVersion</key><string>1.0</string>' \
		'</dict></plist>' > $@

$(TARGET_DIR)/%/Contents/PkgInfo:
	-@mkdir -p $(shell dirname $@)
	@printf 'BNDL????' > $@

$(TARGET_DIR)/%/Resources/empty.lproj:
	-@mkdir -p $@
endif
