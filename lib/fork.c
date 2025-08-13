// implement fork from user space

#include <inc/string.h>
#include <inc/lib.h>
// PTE_COW marks copy-on-write page table entries.
// It is one of the bits explicitly allocated to user processes (PTE_AVAIL).
#define PTE_COW		0x800

//
// Custom page fault handler - if faulting page is copy-on-write,
// map in our own private writable copy.
//
static void
pgfault(struct UTrapframe *utf)
{
	void *addr = (void *) utf->utf_fault_va;
	uint32_t err = utf->utf_err;
	int r;

	// Check that the faulting access was (1) a write, and (2) to a
	// copy-on-write page.  If not, panic.
	// Hint:
	//   Use the read-only page table mappings at uvpt
	//   (see <inc/memlayout.h>).
	// LAB 4: Your code here.
	
	//FEC_WR is error on write 
	cprintf("in here \n");
	
	if ((err & FEC_WR) == 0){
		cprintf("utf eip on error: %x \n", utf->utf_eip);
		panic("pgfault bad address");
	}
	
	pte_t pte = uvpt[PGNUM(addr)];
	if ((pte & PTE_COW) == 0){
		cprintf("utf pte: %x \n", pte);;
		panic("pgfault bad address");
	} 
	// Allocate a new page, map it at a temporary location (PFTEMP),
	// copy the data from the old page to the new page, then move the new
	// page to the old page's address.
	// Hint:
	//   You should make three system calls.

	// LAB 4: Your code here.
	envid_t envid = sys_getenvid();
	//allocate new page at PFTEMP
	
	if ((r = sys_page_alloc(envid, PFTEMP, PTE_W | PTE_U | PTE_P))!= 0){
		panic("pgfault: %e", r);
	}

	memcpy(PFTEMP, (void *) PTE_ADDR(addr), PGSIZE);
	
	if ((r = sys_page_map(envid, PFTEMP, envid, (void *) PTE_ADDR(addr), PTE_W | PTE_U | PTE_P)) != 0){
		panic("pgfault: %e", r);
	}
	
	if ((r = sys_page_unmap(envid, PFTEMP)) != 0 ){
		panic("pgfault: %e", r);
	} 
}

//
// Map our virtual page pn (address pn*PGSIZE) into the target envid
// at the same virtual address.  If the page is writable or copy-on-write,
// the new mapping must be created copy-on-write, and then our mapping must be
// marked copy-on-write as well.  (Exercise: Why do we need to mark ours
// copy-on-write again if it was already copy-on-write at the beginning of
// this function?)
//
// Returns: 0 on success, < 0 on error.
// It is also OK to panic on error.
//
static int
duppage(envid_t envid, unsigned pn)
{
	int r;
	
	// LAB 4: Your code here.
	envid_t parent_envid = sys_getenvid();
	
	int va = pn * PGSIZE;

	//check if page table is writable or copy on write is set then copy on write for parent AND child
	if ((uvpt[pn] & PTE_W) || (uvpt[pn] & PTE_COW)){
		//update child as COW
		if ((r = sys_page_map(parent_envid, (void *) va, envid, (void *) va, PTE_COW | PTE_U | PTE_P)) != 0){	
			panic("duppage: %e", r);
		} 
		//update mapping in parent directory COW
		if ((r = sys_page_map(parent_envid, (void *) va, parent_envid, (void *) va, PTE_COW | PTE_U | PTE_P)) != 0){
			panic("duppage: %e", r);
		} 
	}
	else{
		//otherwise we simply assign a read only mapping from parent
		if ((r = sys_page_map(parent_envid, (void *) va, envid, (void *) va, PTE_U | PTE_P)) != 0){
			panic("duppage: %e", r);
		}
	}

	return 0;
}

//
// User-level fork with copy-on-write.
// Set up our page fault handler appropriately.
// Create a child.
// Copy our address space and page fault handler setup to the child.
// Then mark the child as runnable and return.
//
// Returns: child's envid to the parent, 0 to the child, < 0 on error.
// It is also OK to panic on error.
//
// Hint:
//   Use uvpd, uvpt, and duppage.
//   Remember to fix "thisenv" in the child process.
//   Neither user exception stack should ever be marked copy-on-write,
//   so you must allocate a new page for the child's user exception stack.
//
envid_t
fork(void)
{
	// LAB 4: Your code here.
	
	//set up page handler appropriately
	set_pgfault_handler(&pgfault);

	//create a child
	envid_t temp;
	//will be 0 in child
	temp = sys_exofork();
	
	if (temp == 0){
		//fix thisenv
		//ENVX gives us index from envid (MACRO) 
		thisenv = &envs[ENVX(sys_getenvid())];
		//return 0 for child
		return 0;
	}

	// copy address space mappings to child
	for (int i = 0; i < USTACKTOP; i += PGSIZE){
		//check if a page exists in page table and page directory
		//use top bits of VA to get page directory 
		pde_t pde = uvpd[PDX(i)];
		pte_t pte;
		//use page number to get page table
		if (pde != 0){ 
			pte = uvpt[PGNUM(i)];
		} 
		else{
			pte = 0;
		}
		
		if ((pde & PTE_P) && (pte & PTE_P)){
			//duppage checks for page number (use page number) 
			duppage(temp, PGNUM(i));
		}
		
	}

	//allocate a new page for child exeption stack
	//void _pgfault_upcall();
	
	//allocate page at UXSTACKTOP - PGSIZE
	sys_page_alloc(temp, (void *)(UXSTACKTOP - PGSIZE), PTE_W | PTE_U | PTE_P);
	
	sys_env_set_pgfault_upcall(temp, thisenv->env_pgfault_upcall);
	
	//set status of child
	sys_env_set_status(temp, ENV_RUNNABLE);

	return temp; 
}

// Challenge!
int
sfork(void)
{
	panic("sfork not implemented");
	return -E_INVAL;
}
