/* Exercise the exact SC68 MSVC file-descriptor branch on a POSIX host.
 * This is a CRT mock, not a native Windows build. */
#include "../file68/src/vfs68_fd.c"
#include <assert.h>
#include <errno.h>

static int calls, last_flags;
int _sopen_s(int *fd, const char *path, int flags, int sharing, int mode)
{
  ++calls;
  last_flags = flags;
  assert(sharing == _SH_DENYNO);
  assert(mode == (_S_IREAD | _S_IWRITE));
  assert(flags & _O_BINARY);
  *fd = open(path, flags & ~_O_BINARY, mode);
  return *fd < 0 ? errno : 0;
}

int main(void)
{
  const char *path = "test-fd.bin";
  const char data[] = { '\r', '\n', 0x1a, 0, 'X' };
  char got[sizeof(data)];
  vfs68_t *v;
  int fd, before;
  unlink(path);
  v = create(path, -1, VFS68_OPEN_READ);
  assert(v && ifdopen(v) == -1);
  assert(((vfs68_fd_t *)v)->fd == -1);
  ifddestroy(v);

  v = create(path, -1, VFS68_OPEN_WRITE);
  assert(v && ifdopen(v) == 0);
  assert((last_flags & (O_ACCMODE | O_CREAT | O_TRUNC)) == (O_WRONLY | O_CREAT | O_TRUNC));
  assert(ifdwrite(v, data, sizeof(data)) == sizeof(data));
  before = calls;
  assert(ifdopen(v) == -1 && calls == before);
  assert(ifdclose(v) == 0);
  ifddestroy(v);

  v = create(path, -1, VFS68_OPEN_READ);
  assert(v && ifdopen(v) == 0);
  assert((last_flags & (O_ACCMODE | O_CREAT | O_TRUNC)) == O_RDONLY);
  assert(ifdread(v, got, sizeof(got)) == sizeof(got));
  assert(!memcmp(data, got, sizeof(data)));
  assert(ifdclose(v) == 0);
  ifddestroy(v);

  v = create(path, -1, VFS68_OPEN_READ | VFS68_OPEN_WRITE);
  assert(v && ifdopen(v) == 0);
  assert((last_flags & (O_ACCMODE | O_CREAT | O_TRUNC)) == (O_RDWR | O_CREAT));
  assert(ifdlength(v) == sizeof(data));
  assert(ifdclose(v) == 0);
  ifddestroy(v);

  fd = open(path, O_RDONLY);
  assert(fd >= 0);
  v = create(0, fd, VFS68_OPEN_READ);
  before = calls;
  assert(v && ifdopen(v) == 0 && calls == before);
  assert(ifdread(v, got, sizeof(got)) == sizeof(got));
  assert(!memcmp(data, got, sizeof(data)));
  assert(ifdclose(v) == 0);
  ifddestroy(v);
  assert(unlink(path) == 0);
  puts("MSVC fd mock: all checks passed");
  return 0;
}
