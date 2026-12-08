typedef unsigned int u32;
typedef unsigned char u8;

#define IMG_BASE 0x400000u
#define FN_OODLE1 0x8f77a0u
#define IAT_MEMCPY 0x92c600u
#define IAT_MEMSET 0x92c7f8u
#define CB_ALLOC 0xb346e4u
#define CB_FREE 0xb34774u

static int sys3(int n, int a, int b, int c)
{
	int r;
	__asm__ volatile("int $0x80" : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c) : "memory");
	return r;
}

static int sys6(int n, int a, int b, int c, int d, int e, int f)
{
	int r;
	__asm__ volatile("push %%ebp\n\tmov %7, %%ebp\n\tint $0x80\n\tpop %%ebp"
			 : "=a"(r) : "a"(n), "b"(a), "c"(b), "d"(c), "S"(d), "D"(e), "m"(f) : "memory");
	return r;
}

static void die(int code) { sys3(1, code, 0, 0); for (;;) {} }

static void put(const char *s)
{
	int n = 0;
	while (s[n]) n++;
	sys3(4, 2, (int)s, n);
}

static void *mmap_any(u32 size)
{
	int r = sys6(192, 0, (int)size, 7, 0x22, -1, 0);
	if (r < 0 && r > -4096) { put("mmap failed\n"); die(2); }
	return (void *)r;
}

static void *__attribute__((cdecl)) my_memcpy(void *d, const void *s, u32 n)
{
	u8 *a = d; const u8 *b = s;
	while (n--) *a++ = *b++;
	return d;
}

static void *__attribute__((cdecl)) my_memset(void *d, int v, u32 n)
{
	u8 *a = d;
	while (n--) *a++ = (u8)v;
	return d;
}

static u8 *heap;
static u32 heap_used, heap_size;

static void *__attribute__((cdecl)) my_alloc(const char *file, int line, int align, int size)
{
	u32 p;
	(void)file; (void)line;
	if (align < 4) align = 4;
	p = (heap_used + (u32)align - 1) & ~((u32)align - 1);
	if (p + (u32)size > heap_size) { put("heap exhausted\n"); die(3); }
	heap_used = p + (u32)size;
	return heap + p;
}

static void __attribute__((cdecl)) my_free(const char *file, int line, void *m)
{
	(void)file; (void)line; (void)m;
}

static int read_all(int fd, u8 *buf, u32 n)
{
	u32 got = 0;
	while (got < n) {
		int r = sys3(3, fd, (int)(buf + got), (int)(n - got));
		if (r <= 0) return -1;
		got += (u32)r;
	}
	return 0;
}

static int write_all(int fd, const u8 *buf, u32 n)
{
	u32 put_n = 0;
	while (put_n < n) {
		int r = sys3(4, fd, (int)(buf + put_n), (int)(n - put_n));
		if (r <= 0) return -1;
		put_n += (u32)r;
	}
	return 0;
}

static int call_oodle1(u8 *comp, u32 comp_size, u32 s0, u32 s1, u32 s2, u8 *out)
{
	int r, c2, d2;
	u32 args[5];
	args[0] = 0;
	args[1] = s0;
	args[2] = s1;
	args[3] = s2;
	args[4] = (u32)out;
	__asm__ volatile(
		"push 16(%%edx)\n\t"
		"push 12(%%edx)\n\t"
		"push 8(%%edx)\n\t"
		"push 4(%%edx)\n\t"
		"push 0(%%edx)\n\t"
		"call *%%ebx\n\t"
		"add $20, %%esp\n\t"
		: "=a"(r), "=c"(c2), "=d"(d2)
		: "a"(comp), "c"(comp_size), "d"(args), "b"(FN_OODLE1)
		: "memory");
	return r & 0xff;
}

int main(int argc, char **argv)
{
	int fd, i;
	u32 img_size, hdr[5];
	u8 *img;
	if (argc != 4) { put("usage: loader image.bin jobs.bin out.bin\n"); return 1; }
	fd = sys3(5, (int)argv[1], 0, 0);
	if (fd < 0) { put("cannot open image\n"); return 1; }
	if (read_all(fd, (u8 *)&img_size, 4)) return 1;
	img = (u8 *)sys6(192, IMG_BASE, (int)img_size, 7, 0x32, -1, 0);
	if ((u32)img != IMG_BASE) { put("cannot map image at base\n"); return 1; }
	if (read_all(fd, img, img_size)) { put("short image\n"); return 1; }
	sys3(6, fd, 0, 0);
	*(u32 *)IAT_MEMCPY = (u32)my_memcpy;
	*(u32 *)IAT_MEMSET = (u32)my_memset;
	*(u32 *)CB_ALLOC = (u32)my_alloc;
	*(u32 *)CB_FREE = (u32)my_free;
	heap_size = 64u << 20;
	heap = mmap_any(heap_size);
	fd = sys3(5, (int)argv[2], 0, 0);
	if (fd < 0) { put("cannot open jobs\n"); return 1; }
	{
		int out = sys3(5, (int)argv[3], 01101, 0644);
		if (out < 0) { put("cannot open out\n"); return 1; }
		for (i = 0;; i++) {
			u8 *comp, *dec;
			if (read_all(fd, (u8 *)hdr, 20)) break;
			if (hdr[0] != 0x4a4f4231u) { put("bad job\n"); return 1; }
			heap_used = 0;
			comp = my_alloc(0, 0, 4, (int)hdr[1] + 8);
			dec = my_alloc(0, 0, 4, (int)hdr[4] + 8);
			if (read_all(fd, comp, hdr[1])) { put("short job\n"); return 1; }
			if (!call_oodle1(comp, hdr[1], hdr[2], hdr[3], hdr[4], dec)) { put("decompress failed\n"); return 1; }
			if (write_all(out, dec, hdr[4])) return 1;
		}
		sys3(6, out, 0, 0);
	}
	return 0;
}

__asm__(
	".globl _start\n"
	"_start:\n"
	"\txor %ebp, %ebp\n"
	"\tmov (%esp), %eax\n"
	"\tlea 4(%esp), %ecx\n"
	"\tand $-16, %esp\n"
	"\tsub $8, %esp\n"
	"\tpush %ecx\n"
	"\tpush %eax\n"
	"\tcall main\n"
	"\tmov %eax, %ebx\n"
	"\tmov $1, %eax\n"
	"\tint $0x80\n");
