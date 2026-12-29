# Freestanding C Driver SDK Makefile
#
# Builds unmodified upstream Linux 6.18.x kernel drivers into standalone
# x86_64 LP64 ELF64 PIE (.udrv) modules with 100% pure R_X86_64_RELATIVE
# relocations, loadable by the uefi-drivers Rust (or future pure-C) UEFI host.
#
# Usage:
#   make test-wpa2
#   make LINUX_SRC=/path/to/linux-6.18.x all
#   make LINUX_SRC=/path/to/linux-6.18.x eth-all check-relocs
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

UPSTREAM_VIRTIO_LINUX_HDRS := \
	virtio.h \
	virtio_anchor.h \
	virtio_byteorder.h \
	virtio_config.h \
	virtio_features.h \
	virtio_net.h \
	virtio_pci_admin.h \
	virtio_pci_legacy.h \
	virtio_pci_modern.h \
	virtio_ring.h

UPSTREAM_VIRTIO_UAPI_HDRS := \
	virtio_config.h \
	virtio_ids.h \
	virtio_net.h \
	virtio_pci.h \
	virtio_ring.h \
	virtio_types.h

CORE_SRCS := src/dde_core.c src/dde_fiber.S
WIFI_SRCS := src/dde_mac80211.c src/dde_wpa2.c

# --- PCI Ethernet driver source lists (upstream Linux 6.18.x) ---
E1000_DIR := $(LINUX_SRC)/drivers/net/ethernet/intel/e1000
E1000_SRCS := \
	src/dde_e1000_glue.c \
	$(E1000_DIR)/e1000_hw.c \
	$(E1000_DIR)/e1000_main.c \
	$(E1000_DIR)/e1000_param.c

E1000E_DIR := $(LINUX_SRC)/drivers/net/ethernet/intel/e1000e
E1000E_SRCS := \
	src/dde_e1000e_glue.c \
	$(E1000E_DIR)/82571.c \
	$(E1000E_DIR)/ich8lan.c \
	$(E1000E_DIR)/80003es2lan.c \
	$(E1000E_DIR)/mac.c \
	$(E1000E_DIR)/manage.c \
	$(E1000E_DIR)/nvm.c \
	$(E1000E_DIR)/phy.c \
	$(E1000E_DIR)/param.c \
	$(E1000E_DIR)/netdev.c

IGB_DIR := $(LINUX_SRC)/drivers/net/ethernet/intel/igb
IGB_SRCS := \
	src/dde_igb_glue.c \
	$(IGB_DIR)/igb_main.c \
	$(IGB_DIR)/e1000_82575.c \
	$(IGB_DIR)/e1000_mac.c \
	$(IGB_DIR)/e1000_nvm.c \
	$(IGB_DIR)/e1000_phy.c \
	$(IGB_DIR)/e1000_mbx.c \
	$(IGB_DIR)/e1000_i210.c

IGC_DIR := $(LINUX_SRC)/drivers/net/ethernet/intel/igc
IGC_SRCS := \
	src/dde_igc_glue.c \
	$(IGC_DIR)/igc_main.c \
	$(IGC_DIR)/igc_mac.c \
	$(IGC_DIR)/igc_i225.c \
	$(IGC_DIR)/igc_base.c \
	$(IGC_DIR)/igc_nvm.c \
	$(IGC_DIR)/igc_phy.c

REALTEK_DIR := $(LINUX_SRC)/drivers/net/ethernet/realtek
R8139CP_SRCS := $(REALTEK_DIR)/8139cp.c
R8169_SRCS := \
	$(REALTEK_DIR)/r8169_main.c \
	$(REALTEK_DIR)/r8169_firmware.c \
	$(REALTEK_DIR)/r8169_phy_config.c

PCNET32_DIR := $(LINUX_SRC)/drivers/net/ethernet/amd
PCNET32_SRCS := $(PCNET32_DIR)/pcnet32.c

NE2K_DIR := $(LINUX_SRC)/drivers/net/ethernet/8390
NE2K_SRCS := \
	$(NE2K_DIR)/8390.c \
	$(NE2K_DIR)/ne2k-pci.c

VMXNET3_DIR := $(LINUX_SRC)/drivers/net/vmxnet3
VMXNET3_SRCS := \
	src/dde_vmxnet3_glue.c \
	$(VMXNET3_DIR)/vmxnet3_drv.c

VIRTIO_DIR := $(LINUX_SRC)/drivers/virtio
VIRTIO_NET_SRCS := \
	src/dde_virtio_bus.c \
	$(VIRTIO_DIR)/virtio_ring.c \
	$(VIRTIO_DIR)/virtio_pci_modern_dev.c \
	$(VIRTIO_DIR)/virtio_pci_modern.c \
	$(VIRTIO_DIR)/virtio_pci_common.c \
	$(LINUX_SRC)/drivers/net/virtio_net.c

FORCEDETH_DIR := $(LINUX_SRC)/drivers/net/ethernet/nvidia
FORCEDETH_SRCS := $(FORCEDETH_DIR)/forcedeth.c

SKY2_DIR := $(LINUX_SRC)/drivers/net/ethernet/marvell
SKY2_SRCS := $(SKY2_DIR)/sky2.c

ALX_DIR := $(LINUX_SRC)/drivers/net/ethernet/atheros/alx
ALX_SRCS := \
	$(ALX_DIR)/main.c \
	$(ALX_DIR)/hw.c \
	$(ALX_DIR)/ethtool.c

ATL1C_DIR := $(LINUX_SRC)/drivers/net/ethernet/atheros/atl1c
ATL1C_SRCS := \
	$(ATL1C_DIR)/atl1c_main.c \
	$(ATL1C_DIR)/atl1c_hw.c \
	$(ATL1C_DIR)/atl1c_ethtool.c

# --- Wi-Fi driver source lists ---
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

ETH_TARGETS := \
	e1000 e1000e igb 8139cp pcnet32 ne2k_pci vmxnet3 virtio_net \
	r8169 igc forcedeth sky2 alx atl1c

ETH_UDRVS := $(patsubst %,$(OUT)/%.udrv,$(ETH_TARGETS))
ALL_UDRVS := $(ETH_UDRVS) $(OUT)/sim80211.udrv $(OUT)/mt7921e.udrv

.PHONY: all eth-all $(ETH_TARGETS) sim80211 mt7921e test-wpa2 check-relocs clean check-linux-src

all: eth-all sim80211 mt7921e check-relocs

eth-all: $(ETH_UDRVS)

check-linux-src:
	@if [ -z "$(LINUX_SRC)" ] || [ ! -d "$(LINUX_SRC)/drivers/net" ]; then \
		echo "ERROR: Set LINUX_SRC=/path/to/linux-6.18.x source tree"; \
		exit 1; \
	fi

$(OUT)/upstream_hdrs/.stamp: check-linux-src
	@mkdir -p $(OUT)/upstream_hdrs/linux $(OUT)/upstream_hdrs/uapi/linux
	@for h in $(UPSTREAM_SPEC_HDRS); do \
		cp "$(LINUX_SRC)/$$h" "$(OUT)/upstream_hdrs/"; \
	done
	@for h in $(UPSTREAM_VIRTIO_LINUX_HDRS); do \
		cp "$(LINUX_SRC)/include/linux/$$h" "$(OUT)/upstream_hdrs/linux/"; \
	done
	@for h in $(UPSTREAM_VIRTIO_UAPI_HDRS); do \
		cp "$(LINUX_SRC)/include/uapi/linux/$$h" "$(OUT)/upstream_hdrs/uapi/linux/"; \
	done
	@touch $@

e1000: $(OUT)/e1000.udrv
$(OUT)/e1000.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(E1000_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"e1000\" \
		-I$(E1000_DIR) $(CORE_SRCS) $(E1000_SRCS) $(LDFLAGS) -o $@

e1000e: $(OUT)/e1000e.udrv
$(OUT)/e1000e.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(E1000E_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"e1000e\" \
		-I$(E1000E_DIR) $(CORE_SRCS) $(E1000E_SRCS) $(LDFLAGS) -o $@

igb: $(OUT)/igb.udrv
$(OUT)/igb.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(IGB_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"igb\" \
		-I$(IGB_DIR) $(CORE_SRCS) $(IGB_SRCS) $(LDFLAGS) -o $@

igc: $(OUT)/igc.udrv
$(OUT)/igc.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(IGC_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"igc\" \
		-I$(IGC_DIR) $(CORE_SRCS) $(IGC_SRCS) $(LDFLAGS) -o $@

8139cp: $(OUT)/8139cp.udrv
$(OUT)/8139cp.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(R8139CP_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"8139cp\" \
		-I$(REALTEK_DIR) $(CORE_SRCS) $(R8139CP_SRCS) $(LDFLAGS) -o $@

r8169: $(OUT)/r8169.udrv
$(OUT)/r8169.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(R8169_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"r8169\" \
		-I$(REALTEK_DIR) $(CORE_SRCS) $(R8169_SRCS) $(LDFLAGS) -o $@

pcnet32: $(OUT)/pcnet32.udrv
$(OUT)/pcnet32.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(PCNET32_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"pcnet32\" \
		-I$(PCNET32_DIR) $(CORE_SRCS) $(PCNET32_SRCS) $(LDFLAGS) -o $@

ne2k_pci: $(OUT)/ne2k_pci.udrv
$(OUT)/ne2k_pci.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(NE2K_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"ne2k_pci\" \
		-I$(NE2K_DIR) $(CORE_SRCS) $(NE2K_SRCS) $(LDFLAGS) -o $@

vmxnet3: $(OUT)/vmxnet3.udrv
$(OUT)/vmxnet3.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(VMXNET3_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"vmxnet3\" \
		-I$(VMXNET3_DIR) $(CORE_SRCS) $(VMXNET3_SRCS) $(LDFLAGS) -o $@

virtio_net: $(OUT)/virtio_net.udrv
$(OUT)/virtio_net.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(VIRTIO_NET_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"virtio_net\" \
		-I$(VIRTIO_DIR) $(CORE_SRCS) $(VIRTIO_NET_SRCS) $(LDFLAGS) -o $@

forcedeth: $(OUT)/forcedeth.udrv
$(OUT)/forcedeth.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(FORCEDETH_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"forcedeth\" \
		-I$(FORCEDETH_DIR) $(CORE_SRCS) $(FORCEDETH_SRCS) $(LDFLAGS) -o $@

sky2: $(OUT)/sky2.udrv
$(OUT)/sky2.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(SKY2_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"sky2\" \
		-I$(SKY2_DIR) $(CORE_SRCS) $(SKY2_SRCS) $(LDFLAGS) -o $@

alx: $(OUT)/alx.udrv
$(OUT)/alx.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(ALX_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"alx\" \
		-I$(ALX_DIR) $(CORE_SRCS) $(ALX_SRCS) $(LDFLAGS) -o $@

atl1c: $(OUT)/atl1c.udrv
$(OUT)/atl1c.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(ATL1C_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"atl1c\" \
		-I$(ATL1C_DIR) $(CORE_SRCS) $(ATL1C_SRCS) $(LDFLAGS) -o $@

sim80211: $(OUT)/sim80211.udrv
$(OUT)/sim80211.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(WIFI_SRCS) src/dde_sim80211.c $(E1000_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"sim80211\" \
		-I$(E1000_DIR) \
		$(CORE_SRCS) $(WIFI_SRCS) src/dde_sim80211.c $(E1000_SRCS) $(LDFLAGS) -o $@

mt7921e: $(OUT)/mt7921e.udrv
$(OUT)/mt7921e.udrv: $(OUT)/upstream_hdrs/.stamp $(CORE_SRCS) $(WIFI_SRCS) $(MT7921E_SRCS)
	@mkdir -p $(OUT)
	$(CC) $(BASE_CFLAGS) -DKBUILD_MODNAME=\"mt7921e\" \
		-I$(MT76_DIR) -I$(MT76_DIR)/mt7921 \
		$(CORE_SRCS) $(WIFI_SRCS) $(MT7921E_SRCS) $(LDFLAGS) -o $@

check-relocs: $(ALL_UDRVS)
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
