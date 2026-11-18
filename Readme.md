## Linux karnel mod
This is for my exercise. v6.1 kernel build env is needed.

```
git clone --depth 1 https://github.com/devformoonlight/nakafs.git
cd nakafsnakafs
```
```
make
sudo make install
suo modprobe 
```
```
lsmod | grep nakafs
modinfo nakafs
```
```
mkdir -p ~/mnt_nakafs
sudo mount -t nakafs none ~/mnt_nakafs
```
```
sudo chown ec2-user:ec2-user ~/mnt_nakafs
echo "Hello, Nakafs!" > ~/mnt_nakafs/test.txt
stat ~/mnt_nakafs/test.txt
```
```
sudo umount ~/mnt_nakafs
sudo modprobe -r nakafs
```
thats all.


NUMA最適化：メモリ・スレッド・コ・スケジューリング
目的：メモリ・スレッド・コ・スケジューリング
Linuxカーネルでは、メモリ、CPU番号、スレッドを関連付けており、その関係が崩れない方が性能が出せる、

コンポーネント

CPU
int cpu;
for_each_possible_cpu(cpu) {}
for_each_online_cpu(cpu) {  
    cpu_to_node(cpu); 
    struct cpu_cacheinfo *this_cpu_ci = get_cpu_cacheinfo(cpu);
    this_cpu_ci->num_levels;
    this_cpu_ci->num_leaves;
    for (i = 0; i < this_cpu_ci->num_leaves; i++) {
        struct cacheinfo *this_leaf = &this_cpu_ci->info_list[i];
        this_leaf->type;
    }
}

NUMAのーど
int node,cpu;
for_each_online_node(node){
    const struct cpumask *mask = cpumask_of_node(node);
    for_each_cpu(cpu, mask) {
    }
    struct pglist_data *pgdat = NODE_DATA(node);
    pgdat->node_start_pfn;
    pgdat->node_present_pages;
    pgdat->node_spanned_pages;
}

struct pci_dev *pdev = NULL;
for_each_pci_dev(pdev) {
    int node = dev_to_node(&pdev->dev);
    pdev->vendor; 
    pdev->device;
}
スレッド　
cpumask_var_tは関数内ローカル用
struct cpumask new_mask;
cpumask_clear(&new_mask);
cpumask_set_cpu(0, &new_mask);
set_cpus_allowed_ptr(current,&new_mask)
cpumask_copy(&mask, &current->cpus_mask);
for_each_cpu(cpu, &mask) {
    pr_info("Allowed CPU: %d\n", cpu);
}
for_each_online_cpu(cpu) {
    node = cpu_to_node(cpu);
}

struct task_struct *task;
rcu_read_lock();
for_each_process(task) {
    int current_cpu = task_cpu(task);
    task->pid
    task->comm
    current_cpu
}
rcu_read_unlock();

int current_node = numa_node_id();
int cpuno = smp_processor_id

rcu_read_lock();
task = find_task_by_vpid(pid);
get_task_struct(task);
rcu_read_unlock();

mm = get_task_mm(task);
put_task_struct(task);
down_read(&mm->mmap_lock);

up_read(&mm->mmap_lock);
mmput(mm);
メモリ

static struct page *my_page = NULL;
void *vaddr;
LIST_HEAD(pagelist);

my_page=alloc_pages_node(ALLOC_NODE, GFP_KERNEL, ALLOC_ORDER);
vaddr = page_address(my_page);
nid = page_to_nid(my_page);

INIT_LIST_HEAD(&my_page->lru);
list_add_tail(&my_page->lru, &pagelist);
migrate_pages(&pagelist, my_get_new_page,
     NULL, (unsigned long)DST_NODE, MIGRATE_SYNC, MR_SYSCALL);
__free_pages(my_page, ALLOC_ORDER);
my_page = NULL;


ページ
page=follow_page_mask(vma,start,flag,&ctx)
get_user_pages_remote(vma,start,nrpages,flg,page**,locked*)
walk_page_range(mm,start,end,mm_walk_ops,*private)
get_page_unless_zero(*page)
isolate_lru_page(*page)
putback_lru_page(*page)
put_page(page)
putback_movable_pages(list*)

ロック
rwsem、task_lock
pte_offset_map_lock


wake_up_process(task)
try_to_wake_up(task,state,0)
perf_event_create_kernel_counter(
 attr,cpu,task,handler,context)



監視スレッド
　rcu_read_lock（）
　for_each_process(task) {
　対象ページ＝リモートアクセスのページを探す（）
　対象ノード＝page_to_nid（ぺーじ）このページに紐づくノード
　ローカルのーど＝このページが本来紐づくべきノードを取得（）
　if( 対象ノード != ローカルのーど)
　　isolate_lru_page（対象ページ）
　　　migrate_pages（ローカルノード）
　}
　rcu_read_unlock
