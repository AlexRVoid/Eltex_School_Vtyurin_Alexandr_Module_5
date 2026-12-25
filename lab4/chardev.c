#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/fs.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/uaccess.h>

#define SUCCESS     0
#define DEVICE_NAME "chardev"
#define BUF_LEN     80
#define MINOR_START 0

static int device_open(struct inode *, struct file *);
static int device_release(struct inode *, struct file *);
static ssize_t device_read(struct file *, char __user *, size_t, loff_t *);
static ssize_t device_write(struct file *, const char __user *, size_t, loff_t *);

enum {
	CDEV_NOT_USED = 0,
	CDEV_EXCLUSIVE_OPEN = 1,
};

static int major;
static atomic_t already_open = ATOMIC_INIT(CDEV_NOT_USED);
static char msg[BUF_LEN];
static struct class *cls;

static const struct file_operations chardev_fops = {
	.read    = device_read,
	.write   = device_write,
	.open    = device_open,
	.release = device_release,
};

static int __init chardev_init(void)
{
	struct device *dev;

	major = register_chrdev(0, DEVICE_NAME, &chardev_fops);
	if (major < 0) {
		pr_alert("Registering char device failed with %d\n", major);
		return major;
	}
	pr_info("I was assigned major number %d.\n", major);

	cls = class_create(DEVICE_NAME);
	if (IS_ERR(cls)) {
		unregister_chrdev(major, DEVICE_NAME);
		return PTR_ERR(cls);
	}

	dev = device_create(cls, NULL, MKDEV(major, MINOR_START), NULL, DEVICE_NAME);
	if (IS_ERR(dev)) {
		class_destroy(cls);
		unregister_chrdev(major, DEVICE_NAME);
		return PTR_ERR(dev);
	}

	pr_info("Device created on /dev/%s\n", DEVICE_NAME);
	return SUCCESS;
}

static void __exit chardev_exit(void)
{
	device_destroy(cls, MKDEV(major, MINOR_START));
	class_destroy(cls);
	unregister_chrdev(major, DEVICE_NAME);
}

static int device_open(struct inode *inode, struct file *file)
{
	(void)inode;
	(void)file;

	if (atomic_cmpxchg(&already_open, CDEV_NOT_USED, CDEV_EXCLUSIVE_OPEN))
		return -EBUSY;

	return SUCCESS;
}

static int device_release(struct inode *inode, struct file *file)
{
	(void)inode;
	(void)file;

	atomic_set(&already_open, CDEV_NOT_USED);
	return SUCCESS;
}

static ssize_t device_read(struct file *filp, char __user *buffer,
			   size_t length, loff_t *offset)
{
	ssize_t bytes_read = 0;
	const char *msg_ptr;

	(void)filp;

	if (!offset || *offset < 0 || *offset >= BUF_LEN)
		return 0;

	if (!msg[*offset]) {
		*offset = 0;
		return 0;
	}

	msg_ptr = msg + *offset;
	while (length && *msg_ptr) {
		if (put_user(*(msg_ptr++), buffer++))
			return -EFAULT;
		length--;
		bytes_read++;
	}

	*offset += bytes_read;
	return bytes_read;
}

static ssize_t device_write(struct file *filp, const char __user *buff,
			    size_t len, loff_t *offset)
{
	size_t to_copy;

	(void)filp;

	if (len == 0)
		return 0;

	to_copy = (len >= BUF_LEN) ? (BUF_LEN - 1) : len;

	if (copy_from_user(msg, buff, to_copy))
		return -EFAULT;

	msg[to_copy] = '\0';
	if (offset)
		*offset = 0;

	if (to_copy < len)
		pr_warn("chardev: write truncated: %zu of %zu bytes\n", to_copy, len);

	return (ssize_t)len;
}


MODULE_AUTHOR("Vtyurin");
MODULE_DESCRIPTION("Модуль ядра для обмена информации kernelspace с userspace через chardev (/dev/chardev)");
MODULE_LICENSE("GPL");

module_init(chardev_init); 
module_exit(chardev_exit); 