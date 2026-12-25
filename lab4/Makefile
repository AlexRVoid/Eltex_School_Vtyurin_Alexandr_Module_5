obj-m += chardev.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
	rm -rf *.o *.mod *.mod.c .*.cmd modules.order Module.symvers .tmp_versions

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
