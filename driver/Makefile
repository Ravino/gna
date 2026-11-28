# Out-of-tree build of the Intel GNA DRM driver, v5 series ported to Linux 7.3
obj-m += gna.o
gna-y := gna_device.o gna_hw.o gna_ioctl.o gna_mem.o gna_pci.o gna_request.o gna_score.o
ccflags-y += -I$(src)/include -I$(src) -I$(srctree)/include/uapi/drm
KDIR ?= /lib/modules/$(shell uname -r)/build
all:
	$(MAKE) -C $(KDIR) M=$(CURDIR) modules
clean:
	$(MAKE) -C $(KDIR) M=$(CURDIR) clean
