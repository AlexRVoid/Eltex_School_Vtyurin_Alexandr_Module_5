#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/proc_fs.h>
#include <linux/sched.h>
#include <linux/uaccess.h>
#include <linux/slab.h>

#define PROC_NAME      "lab2_proc"
#define PROC_MODE      0664
#define MAX_MSG_LEN    256

static char *msg;
static size_t msg_len;

static ssize_t read_proc(struct file *filp, char __user *buf, size_t count, loff_t *offp)
{
	if (!msg || !offp){
        pr_err("read_proc: msg, offp - NULL\n");
		return -EINVAL;
    }

	if (*offp < 0 || (size_t)*offp >= msg_len){
		return 0;
    }

	if (count > msg_len - (size_t)*offp){
		count = msg_len - (size_t)*offp;
    }

	if (copy_to_user(buf, msg + *offp, count)){
        pr_err("read_proc: copy_to_user failed\n");
		return -EFAULT;
    }

	*offp += (loff_t)count;
	return (ssize_t)count;
}

static ssize_t write_proc(struct file *filp, const char __user *buf, size_t count, loff_t *offp)
{
	size_t copy_len;

	if (!msg || !offp){
        pr_err("write_proc: msg, offp - NULL\n");
		return -EINVAL;
    }

	if (*offp != 0){
        pr_err("write_proc: offp != 0\n");
		return -EINVAL;
    }

	if (count == 0){
		return 0;
    }

	copy_len = (count < MAX_MSG_LEN) ? count : MAX_MSG_LEN;

	if (copy_from_user(msg, buf, copy_len)){
        pr_err("write_proc: copy_from_user failed\n");
		return -EFAULT;
    }
    
	msg_len = copy_len;
	*offp = (loff_t)copy_len;

	/* Возвращаем исходный count, чтобы echo/shell не повторяли запись */
	return (ssize_t)count;
}

static const struct proc_ops proc_fops = {
    .proc_read  = read_proc,
    .proc_write = write_proc,
};

static int create_new_proc_entry(void)
{
	msg = kmalloc(MAX_MSG_LEN, GFP_KERNEL);
	if (!msg){
        pr_err("create_new_proc_entry: kmalloc failed\n");
		return -ENOMEM;
    }
	msg_len = 0;

	if (!proc_create(PROC_NAME, PROC_MODE, NULL, &proc_fops)) {
        pr_err("create_new_proc_entry: proc_create failed\n");
		kfree(msg);
		msg = NULL;
		return -ENOMEM;
	}

	return 0;
}

static int __init proc_init(void)
{
	return create_new_proc_entry();
}

static void __exit proc_cleanup(void)
{
	remove_proc_entry(PROC_NAME, NULL);
	kfree(msg);
	msg = NULL;
	msg_len = 0;
}

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Vtyurin");
MODULE_DESCRIPTION("Модуль ядра для обмена информацией с userspace через proc.");

module_init(proc_init);
module_exit(proc_cleanup);