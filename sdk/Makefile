# Freestanding C Driver SDK Makefile
#
# Builds unmodified upstream Linux 6.18.x kernel drivers into standalone
# x86_64 LP64 ELF64 PIE (.udrv) modules with 100% pure R_X86_64_RELATIVE
# relocations, loadable by the uefi-drivers Rust (or future pure-C) UEFI host.
#
# Usage:
#   make test-wpa2
#   make LINUX_SRC=/path/to/linux-6.18.x all
#   make LINUX_SRC=/path/to/linux-6.18.x CC=clang all

CC      ?= gcc
HOST_CC ?= $(CC)
READELF ?= readelf
OUT     ?= build

IS_CLANG := $(shell $(CC) --version 2>&1 | grep -qi clang && echo 1 || echo 0)

BASE_CFLAGS := \
	-std=gnu11 -O2 -ffreestanding -fPIC -fno-plt -fvisibility=hidden \
	-mno-red-zone -mno-mmx -mno-sse -mno-sse2 \
	-fno-stack-protector -fno-builtin \
	-fno-asynchronous-unwind-tables -fno-unwind-tables \
	-Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers \
	-Wno-pointer-arith -Wno-unused-function -Wno-switch \
	-D__KERNEL__ -Iinclude -I../abi -I$(OUT)

ifeq ($(IS_CLANG),1)
	BASE_CFLAGS += -Wno-incompatible-pointer-types-discards-qualifiers
else
	BASE_CFLAGS += -Wno-discarded-qualifiers -Wno-pointer-sign -Wno-address-of-packed-member
endif

LDFLAGS := \
	-nostdlib -Wl,-shared -Wl,-Bsymbolic -Wl,--no-undefined \
	-Wl,-z,max-page-size=4096 -Wl,-e,dde_module_entry \
	-Wl,--export-dynamic-symbol=dde_module_entry

UPSTREAM_SPEC_HDRS := \
	include/linux/bitfield.h \
	include/linux/ieee80211.h \
	include/linux/ieee80211-ht.h \
	include/linux/ieee80211-vht.h \
	include/linux/ieee80211-he.h \
	include/linux/ieee80211-eht.h \
	include/linux/ieee80211-mesh.h \
	include/net/ieee80211_radiotap.h \
	include/uapi/linux/nl80211.h

CORE_SRCS := src/dde_core.c src/dde_fiber.S
WIFI_SRCS := src/dde_mac80211.c src/dde_wpa2.c

E1000_SRCS := \
	src/dde_e1000_glue.c \
	$(LINUX_SRC)/drivers/net/ethernet/intel/e1000/e1000_hw.c \
	$(LINUX_SRC)/drivers/net/ethernet/intel/e1000/e1000_main.c \
	$(LINUX_SRC)/drivers/net/ethernet/intel/e1000/e1000_param.c

MT76_DIR := $(LINUX_SRC)/drivers/net/wireless/mediatek/mt76
MT7921E_SRCS := \
	src/dde_mt7921e_stubs.c \
	$(MT76_DIR)/agg-rx.c \
	$(MT76_DIR)/channel.c \
	$(MT76_DIR)/dma.c \
	$(MT76_DIR)/eeprom.c \
	$(MT76_DIR)/mac80211.c \
	$(MT76_DIR)/mcu.c \
	$(MT76_DIR)/mmio.c \
	$(MT76_DIR)/mt76_connac3_mac.c \
	$(MT76_DIR)/mt76_connac_mac.c \
	$(MT76_DIR)/mt76_connac_mcu.c \
	$(MT76_DIR)/mt7921/init.c \
	$(MT76_DIR)/mt7921/mac.c \
	$(MT76_DIR)/mt7921/main.c \
	$(MT76_DIR)/mt7921/mcu.c \
	$(MT76_DIR)/mt7921/pci.c \
	$(MT76_DIR)/mt7921/pci_mac.c \
	$(MT76_DIR)/mt7921/pci_mcu.c \
	$(MT76_DIR)/mt792x_core.c \
	$(MT76_DIR)/mt792x_dma.c \
	$(MT76_DIR)/mt792x_mac.c \
	$(MT76_DIR)/pci.c \
	$(MT76_DIR)/scan.c \
	$(MT76_DIR)/tx.c \
	$(MT76_DIR)/util.c

.PHONY: all e1000 sim80211 mt7921e test-wpa2 check-relocs clean check-linux-src

all: e1000 sim80211 mt7921e check-relocs

check-linux-src:
	@if [ -z "$(LINUX_SRC)" ] || [ ! -d "$(LINUX_SRC)/drivers/net" ]; then \
		echo "ERROR: Set LINUX_SRC=/path/to/linux-6.18.x source tree"; \
		exit 1; \
	fi

$(OUT)/upstream_hdrs/.stamp: check-linux-src
	@mkdir -p $(OUT)/upstream_hdrs
	@for h in $(UPSTREAM_SPEC_HDRS); do \
		cp "$(LINUX_SRC)/$$h" "$(OUT)/upstream_hdrs/"; \
	done
	@touch $@

e1000: $(OUT)/e1000.udrv
$(OUT)/e1000.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(E1000_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"e1000\" \
		-I$(LINUX_SRC)/drivers/net/ethernet/intel/e1000 \
		$(CORE_SRCS) $(E1000_SRCS) $(LDFLAGS) -o $@

sim80211: $(OUT)/sim80211.udrv
$(OUT)/sim80211.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(WIFI_SRCS) src/dde_sim80211.c $(E1000_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"sim80211\" \
		-I$(LINUX_SRC)/drivers/net/ethernet/intel/e1000 \
		$(CORE_SRCS) $(WIFI_SRCS) src/dde_sim80211.c $(E1000_SRCS) $(LDFLAGS) -o $@

mt7921e: $(OUT)/mt7921e.udrv
$(OUT)/mt7921e.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(WIFI_SRCS) $(MT7921E_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"mt7921e\" \
		-I$(MT76_DIR) -I$(MT76_DIR)/mt7921 \
		$(CORE_SRCS) $(WIFI_SRCS) $(MT7921E_SRCS) $(LDFLAGS) -o $@

check-relocs: $(OUT)/e1000.udrv $(OUT)/sim80211.udrv $(OUT)/mt7921e.udrv
	@for f in $^; do \
		bad=$$($(READELF) -r "$$f" | awk '/R_X86_64_/ && $$3 != "R_X86_64_RELATIVE" {print $$3}'); \
		cnt=$$($(READELF) -r "$$f" | grep -c 'R_X86_64_RELATIVE' || true); \
		if [ -n "$$bad" ]; then \
			echo "FAIL: $$f has non-RELATIVE relocations: $$bad"; \
			exit 1; \
		fi; \
		echo "OK: $$f ($$(stat -c%s "$$f") bytes, $$cnt/$$cnt pure R_X86_64_RELATIVE)"; \
	done

test-wpa2:
	@mkdir -p $(OUT)
	$(HOST_CC) -std=gnu11 -O2 -Wall -Wextra -Iinclude src/dde_wpa2.c tests/dde_wpa2_test.c -o $(OUT)/dde_wpa2_test
	$(OUT)/dde_wpa2_test

clean:
	rm -rf $(OUT)
