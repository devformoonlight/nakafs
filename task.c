

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/kthread.h>
#include <linux/delay.h>

#include "internal.h"

#define NAKA_KTHREAD_ZOMBIE 0x00000001

/*
ebpf
open,load,attach,destroy
open_opts(), max 200 about
*/
static struct naka_ctl{
	vlid	*buf
	u32	flags;
	struct task_struct *thread;
	struct	mutex		mux;
	struct	list_head	list;
	wait_queue_head_t	wait;
} naka_ctl;

struct my_work_item {
    struct list_head list;
    int data;
};

 
static atomic_t work_available = ATOMIC_INIT(0);

static int gettask(void){
	naka_ctl.buf = kmalloc(ALLOC_SIZE, GFP_KERNEL);
	if (!naka_ctl.buf) {
		pr_err("Failed to allocate memory\n");
		return -ENOMEM;
	}
}

static int deltask(void){
	if (naka_ctl.buf) {
		kfree(naka_ctl.buf);
		pr_info("Memory freed\n");
	}
	pr_info("Module unloaded\n");
}
int submit_work(int new_data){
	struct my_work_item *item;
	item = kmalloc(sizeof(*item), GFP_KERNEL);
	if (!item)
		return -ENOMEM;
	item->data = new_data;
	mutex_lock(&naka_ctl.mux);
	list_add_tail(&item->list, &my_work_list);
	mutex_unlock(&naka_ctl.mux);
	wake_up_interruptible(&my_wq);
	return 0;
}


static int thread_fn(void *data) {
	char *name = (char *)data;
	pr_info("MyThread: started with argument: %s\n", name);

	while (!kthread_should_stop()) {
		struct my_work_item *item = NULL;
		
		wait_event_interruptible(naka_ctl.wait, 
			!list_empty(&my_work_list) || kthread_should_stop());
		
		if (kthread_should_stop())
            break;
		
		mutex_lock(&naka_ctl.mux);
		if (naka_ctl.flags & NAKA_KTHREAD_ZOMBIE) {
			mutex_unlock(&naka_ctl.mux);
			goto out;
		}
		if (!list_empty(&my_work_list)) {
			item = list_first_entry(naka_ctl.list_head, struct my_work_item, list);
			list_del(&item->list); // ƒŠƒXƒg‚©‚çØ‚è—£‚·
		}
		mutex_unlock(&naka_ctl.mux);
		if (item) {
			pr_info("my_kthread: processing data = %d\n", item->data);
			 kfree(item);
        }
    }
	mutex_lock(&naka_ctl.mux);
	while (!list_empty(&my_work_list)) {
		struct my_work_item *item = list_first_entry(&my_work_list, struct my_work_item, list);
		list_del(&item->list);
		kfree(item);
    }
	mutex_unlock(&naka_ctl.mux);
	
	pr_info("MyThread: stopping...\n");
	return 0;
}


static void __exit task_exit(void){
	if (my_thread) {
		kthread_stop(my_thread);
		pr_info("Module unloaded and thread stopped\n");
	}
}
static int __init task_init(void) {
    pr_info("Module loaded\n");
	mutex_init(naka_ctl.mux);
	
	init_waitqueue_head(naka_ctl.wait);
	my_thread = kthread_run(thread_fn, "TestArg", "my_kthread");
	if (IS_ERR(my_thread)) {
		pr_err("Failed to create kthread\n");
		return PTR_ERR(my_thread);
	}
	
	
	return 0;
}

