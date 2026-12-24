#include <linux/init.h>
#include <linux/module.h>
#include <linux/errno.h>

static int __init hello_test_init(void)
{
    printk(KERN_ERR "HELLO_KO_INIT_RAN\n");
    return -EAGAIN;
}

module_init(hello_test_init);
MODULE_LICENSE("GPL");
