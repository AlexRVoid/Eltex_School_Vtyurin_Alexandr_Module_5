#include <linux/module.h>
#include <linux/init.h>
#include <linux/tty.h>
#include <linux/kd.h>
#include <linux/vt.h>
#include <linux/console_struct.h>
#include <linux/vt_kern.h>
#include <linux/timer.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>

#define SYSFS_DIR    "systest"
#define LEDS_ATTR_MODE    0660
#define MASK_MIN     0
#define MASK_MAX     7
#define BLINK_DELAY  (HZ / 5)
#define RESTORE_LEDS 0xFF

static struct timer_list my_timer;
static struct tty_driver *my_driver;
static struct kobject *example_kobject;
static int kbled_status;
static int leds_control;

static void my_timer_func(struct timer_list *ptr)
{
	(void)ptr;

	if (leds_control == 0) {
		kbled_status = RESTORE_LEDS;
	} else if (kbled_status == leds_control) {
		kbled_status = RESTORE_LEDS;
	} else {
		kbled_status = leds_control;
	}

	if (my_driver && my_driver->ops && my_driver->ops->ioctl &&
	    vc_cons[fg_console].d && vc_cons[fg_console].d->port.tty)
		my_driver->ops->ioctl(vc_cons[fg_console].d->port.tty, KDSETLED, kbled_status);

	mod_timer(&my_timer, jiffies + BLINK_DELAY);
}

static ssize_t leds_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	(void)kobj;
	(void)attr;
	return sprintf(buf, "%d\n", leds_control);
}

static ssize_t leds_store(struct kobject *kobj, struct kobj_attribute *attr,
			  const char *buf, size_t count)
{
	int val = 0;

	(void)kobj;
	(void)attr;

	if (sscanf(buf, "%d", &val) != 1 || val < MASK_MIN || val > MASK_MAX)
		return -EINVAL;

	leds_control = val;
	if (leds_control == 0 && my_driver && my_driver->ops && my_driver->ops->ioctl &&
	    vc_cons[fg_console].d && vc_cons[fg_console].d->port.tty)
		my_driver->ops->ioctl(vc_cons[fg_console].d->port.tty, KDSETLED, RESTORE_LEDS);

	return count;
}

static struct kobj_attribute leds_attr = __ATTR(leds_control, LEDS_ATTR_MODE, leds_show, leds_store);

static int sys_init(void)
{
	int err;

	example_kobject = kobject_create_and_add(SYSFS_DIR, kernel_kobj);
	if (!example_kobject)
		return -ENOMEM;

	err = sysfs_create_file(example_kobject, &leds_attr.attr);
	if (err) {
		kobject_put(example_kobject);
		example_kobject = NULL;
		return err;
	}

	return 0;
}

static void sys_exit(void)
{
	if (!example_kobject)
		return;

	sysfs_remove_file(example_kobject, &leds_attr.attr);
	kobject_put(example_kobject);
	example_kobject = NULL;
}

static int kbleds_init(void)
{
	if (!vc_cons[fg_console].d || !vc_cons[fg_console].d->port.tty ||
	    !vc_cons[fg_console].d->port.tty->driver)
		return -ENODEV;

	my_driver = vc_cons[fg_console].d->port.tty->driver;
	timer_setup(&my_timer, my_timer_func, 0);
	mod_timer(&my_timer, jiffies + BLINK_DELAY);
	return 0;
}

static void kbleds_cleanup(void)
{
	timer_delete_sync(&my_timer);
	if (my_driver && my_driver->ops && my_driver->ops->ioctl &&
	    vc_cons[fg_console].d && vc_cons[fg_console].d->port.tty)
		my_driver->ops->ioctl(vc_cons[fg_console].d->port.tty, KDSETLED, RESTORE_LEDS);
}

static int __init leds_init(void)
{
	int err = sys_init();

	if (err)
		return err;

	err = kbleds_init();
	if (err) {
		sys_exit();
		return err;
	}

	return 0;
}

static void __exit leds_exit(void)
{
	kbleds_cleanup();
	sys_exit();
}

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Vtyurin");
MODULE_DESCRIPTION("Модуль мигания лампочек клавиатуры с контролем через sysfs");

module_init(leds_init);
module_exit(leds_exit);
