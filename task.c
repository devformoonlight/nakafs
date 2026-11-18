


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
	void	*buf;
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


static int gettask(void){
	naka_ctl.buf = kmalloc(ALLOC_SIZE, GFP_KERNEL);
	if (!naka_ctl.buf) {
		pr_err("Failed to allocate memory\n");
		return -ENOMEM;
	}
	return 0;
}

static int deltask(void){
	if (naka_ctl.buf) {
		kfree(naka_ctl.buf);
		pr_info("Memory freed\n");
	}
	pr_info("Module unloaded\n");
	return 0;
}

int submit_work(int new_data){
	struct my_work_item *item;
	item = kmalloc(sizeof(*item), GFP_KERNEL);
	if (!item)
		return -ENOMEM;
	
	item->data = new_data;
	mutex_lock(&naka_ctl.mux);
	list_add_tail(&item->list, &naka_ctl.list);
	mutex_unlock(&naka_ctl.mux);
	wake_up_interruptible(&naka_ctl.wait);
	return 0;
}

static struct timer_list naka_timer;

static int naka_watchdog(struct timer_list *t){
	struct task_struct *t;
	struct cpumask target_node_mask;
	if (target_pid <= 0)
        goto out_reschedule;
	cpumask_clear(&target_node_mask);
	cpumask_copy(dstp, cpu_online_mask);
	
	rcu_read_lock();
	t = find_task_by_vpid(target_pid);
	if (t) {
		get_task_struct(task);
		rcu_read_unlock();
		ret = set_cpus_allowed_ptr(t, &target_node_mask);
		put_task_struct(t);
		
		if ( ret < 0) {
			pr_info("OK\n");
		}else{
			pr_info("NG\n");
		}
		
	}else {
		rcu_read_unlock();
	}
out_reschedule:
	mod_timer(&naka_timer, jiffies + msecs_to_jiffies(CHECK_INTERVAL_MS));
}
static int naka_watchdog_init(){
	timer_setup(&naka_timer, naka_watchdog, 0);
	mod_timer(&naka_timer, jiffies + msecs_to_jiffies(CHECK_INTERVAL_MS));
}


static int thread_fn(void *data) {
	char *name = (char *)data;
	pr_info("MyThread: started with argument: %s\n", name);
	while (!kthread_should_stop()) {
		int ret=0;
		
		ret = wait_event_interruptible(&naka_ctl.wait,
			!list_empty(&naka_ctl.list) || kthread_should_stop());
		
		if (kthread_should_stop())
			break;
		if (ret == -ERESTARTSYS)
			continue;
		
		mutex_lock(&naka_ctl.mux);
		if (naka_ctl.flags & NAKA_KTHREAD_ZOMBIE) {
			mutex_unlock(&naka_ctl.mux);
			goto out;
		}
		while (!list_empty(&naka_ctl.list)) {
			struct my_work_item *item = NULL;
			
			item = list_first_entry(&naka_ctl.list, struct my_work_item, list);
			list_del(&item->list); // ƒŠƒXƒg‚©‚çØ‚è—£‚·
			
			mutex_unlock(&naka_ctl.mux);
			pr_info("my_kthread: processing data = %d\n", item->data);
			kfree(item);
			mutex_lock(&naka_ctl.mux);
		}
		mutex_unlock(&naka_ctl.mux);
	}
out:
	pr_info("MyThread: stopping...\n");
	return 0;
}


static void __exit task_exit(void){
	//kthread
	if (naka_ctl.thread) {
		kthread_stop(naka_ctl.thread);
		wake_up_interruptible(&naka_ctl.wait);

		pr_info("thread stopped\n");
	}
	{
		struct my_work_item *item, *tmp;
		mutex_lock(&naka_ctl.mux);
		list_for_each_entry_safe(item, tmp, &naka_ctl.list, list) {
			list_del(&item->list);
			kfree(item);
		}
		mutex_unlock(&naka_ctl.mux);
	}
	deltask();
	pr_info("Module unloaded\n");
}


static int __init task_init(void) {
	pr_info("Module loaded\n");
	
	mutex_init(&naka_ctl.mux);
	INIT_LIST_HEAD(&naka_ctl.list);
	init_waitqueue_head(&naka_ctl.wait);
	
	gettask();
	
	naka_ctl.thread = kthread_run(thread_fn, "TestArg", "my_kthread");
	if (IS_ERR(naka_ctl.thread)) {
		pr_err("Failed to create kthread\n");
		return PTR_ERR(naka_ctl.thread);
	}
	return 0;
}

