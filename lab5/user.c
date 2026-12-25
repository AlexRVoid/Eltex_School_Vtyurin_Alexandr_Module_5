#include <errno.h>
#include <linux/netlink.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#define NETLINK_USER 31
#define MAX_PAYLOAD  1024
#define RCV_TIMEOUT_SEC 5

int main(void)
{
	struct sockaddr_nl src_addr;
	struct sockaddr_nl dest_addr;
	struct sockaddr_nl peer_addr;
	struct nlmsghdr *nlh;
	struct iovec iov;
	struct msghdr msg;
	struct timeval tv;
	int sock_fd;
	char input[MAX_PAYLOAD];
	ssize_t n;
	size_t msg_len;
	size_t payload_len;

	printf("Enter message: ");
	if (!fgets(input, sizeof(input), stdin)) {
		perror("fgets");
		return 1;
	}
	input[strcspn(input, "\n")] = '\0';

	if (input[0] == '\0') {
		fprintf(stderr, "empty message, nothing to send\n");
		return 1;
	}

	sock_fd = socket(PF_NETLINK, SOCK_RAW, NETLINK_USER);
	if (sock_fd < 0) {
		perror("socket");
		return 1;
	}

	memset(&src_addr, 0, sizeof(src_addr));
	src_addr.nl_family = AF_NETLINK;
	src_addr.nl_pid = (uint32_t)getpid();

	if (bind(sock_fd, (struct sockaddr *)&src_addr, sizeof(src_addr)) < 0) {
		perror("bind");
		close(sock_fd);
		return 1;
	}

	memset(&dest_addr, 0, sizeof(dest_addr));
	dest_addr.nl_family = AF_NETLINK;
	dest_addr.nl_pid = 0;
	dest_addr.nl_groups = 0;

	nlh = calloc(1, NLMSG_SPACE(MAX_PAYLOAD));
	if (!nlh) {
		perror("calloc");
		close(sock_fd);
		return 1;
	}

	msg_len = strlen(input);
	if (msg_len >= MAX_PAYLOAD)
		msg_len = MAX_PAYLOAD - 1;

	nlh->nlmsg_len = NLMSG_LENGTH((uint32_t)msg_len);
	nlh->nlmsg_pid = (uint32_t)getpid();
	nlh->nlmsg_seq = 1;
	nlh->nlmsg_flags = 0;
	memcpy(NLMSG_DATA(nlh), input, msg_len);

	iov.iov_base = nlh;
	iov.iov_len = nlh->nlmsg_len;

	memset(&msg, 0, sizeof(msg));
	msg.msg_name = &dest_addr;
	msg.msg_namelen = sizeof(dest_addr);
	msg.msg_iov = &iov;
	msg.msg_iovlen = 1;

	tv.tv_sec = RCV_TIMEOUT_SEC;
	tv.tv_usec = 0;
	if (setsockopt(sock_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv)) < 0)
		perror("setsockopt");

	printf("Sending message to kernel\n");
	if (sendmsg(sock_fd, &msg, 0) < 0) {
		perror("sendmsg");
		free(nlh);
		close(sock_fd);
		return 1;
	}

	memset(nlh, 0, NLMSG_SPACE(MAX_PAYLOAD));
	memset(&peer_addr, 0, sizeof(peer_addr));
	iov.iov_base = nlh;
	iov.iov_len = NLMSG_SPACE(MAX_PAYLOAD);

	memset(&msg, 0, sizeof(msg));
	msg.msg_name = &peer_addr;
	msg.msg_namelen = sizeof(peer_addr);
	msg.msg_iov = &iov;
	msg.msg_iovlen = 1;

	printf("Waiting for message from kernel\n");
	n = recvmsg(sock_fd, &msg, 0);
	if (n < 0) {
		perror("recvmsg");
		free(nlh);
		close(sock_fd);
		return 1;
	}

	if ((size_t)n < NLMSG_HDRLEN || nlh->nlmsg_len < NLMSG_HDRLEN) {
		fprintf(stderr, "short netlink message (%zd bytes)\n", n);
		free(nlh);
		close(sock_fd);
		return 1;
	}

	payload_len = (size_t)nlh->nlmsg_len - NLMSG_HDRLEN;
	if (payload_len >= MAX_PAYLOAD)
		payload_len = MAX_PAYLOAD - 1;

	((char *)NLMSG_DATA(nlh))[payload_len] = '\0';
	printf("Received (%zd bytes): %s\n", n, (const char *)NLMSG_DATA(nlh));

	free(nlh);
	close(sock_fd);
	return 0;
}
