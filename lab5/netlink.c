#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <net/sock.h>
#include <linux/netlink.h>
#include <linux/skbuff.h>
#include <net/net_namespace.h>

#define NETLINK_USER 31
#define MAX_PAYLOAD  1024
#define NL_GROUPS    1
#define REPLY_SUFFIX " from kernel"

static struct sock *nl_sk;

static void hello_nl_recv_msg(struct sk_buff *skb)
{
	struct nlmsghdr *in_nlh;
	struct nlmsghdr *out_nlh;
	struct sk_buff *skb_out;
	int pid;
	int in_len;
	int max_in_len;
	int reply_len;
	int res;
	char *dst;

	if (!skb || !nl_sk)
		return;

	in_nlh = nlmsg_hdr(skb);
	if (!nlmsg_ok(in_nlh, skb->len) || in_nlh->nlmsg_len < NLMSG_HDRLEN)
		return;

	pid = in_nlh->nlmsg_pid;
	if (!pid)
		return;

	in_len = (int)in_nlh->nlmsg_len - (int)NLMSG_HDRLEN;
	max_in_len = MAX_PAYLOAD - (int)strlen(REPLY_SUFFIX) - 1;
	if (max_in_len <= 0)
		return;

	if (in_len < 0)
		in_len = 0;

	if (in_len > max_in_len) {
		pr_warn("netlink: input too long (%d), truncating\n", in_len);
		in_len = max_in_len;
	}

	pr_info("Netlink received: %.*s\n", in_len, (const char *)nlmsg_data(in_nlh));

	reply_len = in_len + (int)strlen(REPLY_SUFFIX) + 1;
	skb_out = nlmsg_new((size_t)reply_len, GFP_KERNEL);
	if (!skb_out) {
		pr_err("netlink: failed to allocate skb\n");
		return;
	}

	out_nlh = nlmsg_put(skb_out, 0, in_nlh->nlmsg_seq, NLMSG_DONE, reply_len, 0);
	if (!out_nlh) {
		pr_err("netlink: nlmsg_put failed\n");
		kfree_skb(skb_out);
		return;
	}

	NETLINK_CB(skb_out).dst_group = 0;

	dst = nlmsg_data(out_nlh);
	if (in_len > 0)
		memcpy(dst, nlmsg_data(in_nlh), (size_t)in_len);
	memcpy(dst + in_len, REPLY_SUFFIX, strlen(REPLY_SUFFIX) + 1);

	res = nlmsg_unicast(nl_sk, skb_out, (u32)pid);
	if (res < 0)
		pr_err("netlink: nlmsg_unicast failed: %d\n", res);
}

static struct netlink_kernel_cfg cfg = {
	.groups = NL_GROUPS,
	.input  = hello_nl_recv_msg,
};

static int __init hello_init(void)
{
	nl_sk = netlink_kernel_create(&init_net, NETLINK_USER, &cfg);
	if (!nl_sk) {
		pr_err("netlink: error creating socket\n");
		return -ENOMEM;
	}

	pr_info("netlink: module loaded (protocol %d)\n", NETLINK_USER);
	return 0;
}

static void __exit hello_exit(void)
{
	if (nl_sk) {
		netlink_kernel_release(nl_sk);
		nl_sk = NULL;
	}
	synchronize_net();
	pr_info("netlink: module unloaded\n");
}

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Vtyurin");
MODULE_DESCRIPTION("модуль ядра для обмена информации userspace и kernelspace через netlink");

module_init(hello_init);
module_exit(hello_exit);