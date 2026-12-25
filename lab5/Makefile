obj-m += netlink.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules
	gcc -Wall -Wextra -O2 user.c -o user
	rm -rf *.o *.mod *.mod.c .*.cmd modules.order Module.symvers .tmp_versions .module-common.o

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
