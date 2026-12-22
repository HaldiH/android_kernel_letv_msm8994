/* DEBUG max1 (23.2 bring-up, drop before release): remember who registered each
 * shrinker so a freed-but-still-registered shrinker (kswapd0 "SP or PC abort" in
 * shrink_slab) can be identified, and skip shrinkers whose callbacks are no
 * longer kernel text instead of jumping into garbage. Included by mm/vmscan.c. */
#include <linux/kallsyms.h>

#define SHR_DBG_N 1024
static struct {
	struct shrinker *s;
	void *caller;
	void *fn;
} shr_dbg[SHR_DBG_N];
static DEFINE_SPINLOCK(shr_dbg_lock);

static void shr_dbg_add(struct shrinker *s, void *caller)
{
	int i;
	unsigned long f;

	spin_lock_irqsave(&shr_dbg_lock, f);
	for (i = 0; i < SHR_DBG_N; i++)
		if (!shr_dbg[i].s) {
			shr_dbg[i].s = s;
			shr_dbg[i].caller = caller;
			shr_dbg[i].fn = s->count_objects ? (void *)s->count_objects
							 : (void *)s->shrink;
			break;
		}
	spin_unlock_irqrestore(&shr_dbg_lock, f);
}

static void shr_dbg_del(struct shrinker *s)
{
	int i;
	unsigned long f;

	spin_lock_irqsave(&shr_dbg_lock, f);
	for (i = 0; i < SHR_DBG_N; i++)
		if (shr_dbg[i].s == s)
			shr_dbg[i].s = NULL;
	spin_unlock_irqrestore(&shr_dbg_lock, f);
}

/* true if the shrinker looks sane; otherwise report it once */
static bool shr_dbg_check(struct shrinker *s)
{
	void *fn = s->count_objects ? (void *)s->count_objects : (void *)s->shrink;
	int i;

	if (fn && kernel_text_address((unsigned long)fn))
		return true;
	pr_emerg("max1-shrinker: BAD shrinker %p fn %p (freed but still registered?)\n",
		 s, fn);
	for (i = 0; i < SHR_DBG_N; i++)
		if (shr_dbg[i].s == s)
			pr_emerg("max1-shrinker:   registered by %pS, original fn %pS\n",
				 shr_dbg[i].caller, shr_dbg[i].fn);
	return false;
}
