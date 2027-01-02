#include <compiler.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <time.h>
#if defined(_WINDOWS)
#include "oemtext.h"
#include <common/codecnv/codecnv.h>
#endif
#include <dosio.h>
#if defined(_WINDOWS)
#include <direct.h>
#include <io.h>
#else
#include <sys/time.h>
#include <dirent.h>
#include <unistd.h>
#endif

#if defined(_WINDOWS)
static	OEMCHAR	curpath[MAX_PATH] = OEMTEXT(".\\");
#else
static	OEMCHAR	curpath[MAX_PATH] = OEMTEXT("./");
#endif
static	OEMCHAR	*curfilep = curpath + 2;

void
dosio_init(void)
{

	/* nothing to do */
}

void
dosio_term(void)
{

	/* nothing to do */
}

/* ファイル操作 */
FILEH file_open(const OEMCHAR *path) {
  FILEH hRes = NULL;

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
  hRes = _wfopen(wpath, L"rb+");
#else
  hRes = fopen(path, "rb+");
#endif

  return hRes;
}

FILEH file_open_rb(const OEMCHAR *path) {
  FILEH hRes = NULL;

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
  hRes = _wfopen(wpath, L"rb");
#else
  hRes = fopen(path, "rb");
#endif

  return hRes;
}

FILEH file_open_rw(const OEMCHAR *path) {
  FILEH hRes = NULL;

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
  hRes = _wfopen(wpath, L"rb+");
#else
  hRes = fopen(path, "rb+");
#endif

  return hRes;
}

FILEH file_create(const OEMCHAR *path) {
  FILEH hRes = NULL;

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
	hRes = _wfopen(wpath, L"wb+");
#else
	hRes = fopen(path, "wb+");
#endif

  return hRes;
}

FILEPOS file_seek(FILEH handle, FILEPOS pointer, int method) {
#if defined(SUPPORT_LARGE_HDD)
#if defined (__MINGW32__)
	fseeko64(handle, pointer, method);
	return(ftello64(handle));
#elif defined (_MSC_VER)
	_fseeki64(handle, pointer, method);
	return(_ftelli64(handle));
#else
	fseeko(handle, pointer, method);
	return(ftello(handle));
#endif
#else
	fseek(handle, pointer, method);
	return(ftell(handle));
#endif
}

UINT file_read(FILEH handle, void *data, UINT length) {

	return((UINT)fread(data, 1, length, handle));
}

UINT file_write(FILEH handle, const void *data, UINT length) {

	return((UINT)fwrite(data, 1, length, handle));
}

short file_close(FILEH handle)
{
	/* Seeking back to the WAV header may have flushed a failed write. */
	int failed = ferror(handle);
	return fclose(handle) == 0 && !failed ? 0 : -1;
}

FILELEN file_getsize(FILEH handle) {

#if defined(SUPPORT_LARGE_HDD)
#if defined(_WINDOWS)
	struct _stati64 sb;

	if (_fstati64(_fileno(handle), &sb) == 0) {
		return (FILELEN)sb.st_size;
	}
#else
	struct stat sb;

	if (fstat(fileno(handle), &sb) == 0)
	{
		return (FILELEN)sb.st_size;
	}
#endif
#else
	struct stat sb;

	if (fstat(fileno(handle), &sb) == 0)
	{
		return (FILELEN)sb.st_size;
	}
#endif
	return(0);
}

short file_attr(const OEMCHAR *path) {
  short	attr = 0;

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
  struct _stat sb;
  wchar_t	wpath[MAX_PATH];
  codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
  if(_wstat(wpath, &sb) == 0) {
    if(sb.st_mode & _S_IFDIR) {
      attr |= FILEATTR_DIRECTORY;
    }
	if (!(sb.st_mode & _S_IWRITE)) {
		attr |= FILEATTR_READONLY;
	}
  }
#else
  struct stat sb;
  if(stat(path, &sb) == 0) {
    if(S_ISDIR(sb.st_mode)) {
      attr |= FILEATTR_DIRECTORY;
    }
    if(!(sb.st_mode & S_IWUSR)) {
			attr |= FILEATTR_READONLY;
		}
	}
#endif

	return(attr);
}

static BRESULT cnv_sttime(time_t *t, DOSDATE *dosdate, DOSTIME *dostime) {

struct tm	*ftime;

	ftime = localtime(t);
	if (ftime == NULL) {
		return(FAILURE);
	}
	if (dosdate) {
		dosdate->year = ftime->tm_year + 1900;
		dosdate->month = ftime->tm_mon + 1;
		dosdate->day = ftime->tm_mday;
	}
	if (dostime) {
		dostime->hour = ftime->tm_hour;
		dostime->minute = ftime->tm_min;
		dostime->second = ftime->tm_sec;
	}
	return(SUCCESS);
}

short file_getdatetime(FILEH handle, DOSDATE *dosdate, DOSTIME *dostime) {

#if defined(_WINDOWS)
	struct _stati64 sb;
	if (_fstati64(_fileno(handle), &sb) == 0) {
#else
	struct stat sb;
	if (fstat(fileno(handle), &sb) == 0) {
#endif
		if (cnv_sttime(&sb.st_mtime, dosdate, dostime) == SUCCESS) {
			return(0);
		}
	}
	return(-1);
}

short file_sync(FILEH handle) {

#if defined(_WINDOWS)
	if (!FlushFileBuffers((HANDLE)_get_osfhandle(_fileno(handle)))) {
		return(-1);
	}
	return(0);
#else
	if (fflush(handle) != 0) {
		return(-1);
	}
	return(fsync(fileno(handle)) == 0 ? 0 : -1);
#endif
}

short file_setsize(FILEH handle, FILELEN length) {

#if defined(_WINDOWS)
	FILEPOS cur = file_seek(handle, 0, FSEEK_CUR);
	if (file_seek(handle, length, FSEEK_SET) != length) {
		return(-1);
	}
	if (!SetEndOfFile((HANDLE)_get_osfhandle(_fileno(handle)))) {
		file_seek(handle, cur, FSEEK_SET);
		return(-1);
	}
	file_seek(handle, cur, FSEEK_SET);
	return(0);
#else
	if (fflush(handle) != 0) {
		return(-1);
	}
	return(ftruncate(fileno(handle), (off_t)length) == 0 ? 0 : -1);
#endif
}

short file_setdatetime(FILEH handle, const DOSDATE *dosdate, const DOSTIME *dostime) {

struct tm	tmv;
time_t		mtime;

	if (handle == NULL || dosdate == NULL || dostime == NULL) {
		return(-1);
	}
	memset(&tmv, 0, sizeof(tmv));
	tmv.tm_year = (int)dosdate->year - 1900;
	tmv.tm_mon = (int)dosdate->month - 1;
	tmv.tm_mday = dosdate->day;
	tmv.tm_hour = dostime->hour;
	tmv.tm_min = dostime->minute;
	tmv.tm_sec = dostime->second;
	tmv.tm_isdst = -1;
	mtime = mktime(&tmv);
	if (mtime == (time_t)-1) {
		return(-1);
	}
#if defined(_WINDOWS)
{
	FILETIME ft;
	ULARGE_INTEGER ull;
	ull.QuadPart = ((ULONGLONG)mtime * 10000000ULL) + 116444736000000000ULL;
	ft.dwLowDateTime = ull.LowPart;
	ft.dwHighDateTime = ull.HighPart;
	if (!SetFileTime((HANDLE)_get_osfhandle(_fileno(handle)), NULL, NULL, &ft)) {
		return(-1);
	}
	return(0);
}
#else
{
	struct stat sb;
	struct timeval tv[2];

	if (fstat(fileno(handle), &sb) != 0) {
		return(-1);
	}
	tv[0].tv_sec = sb.st_atime;
	tv[0].tv_usec = 0;
	tv[1].tv_sec = mtime;
	tv[1].tv_usec = 0;
	return(futimes(fileno(handle), tv) == 0 ? 0 : -1);
}
#endif
}

/* short filenames (8.3) have no equivalent outside Windows FAT/NTFS */
BRESULT file_getshortname(const OEMCHAR *path, OEMCHAR *shortname, UINT cchShortName) {

#if defined(_WINDOWS)
	if (GetShortPathNameA(path, shortname, cchShortName) != 0) {
		return(SUCCESS);
	}
#else
	(void)path;
	(void)shortname;
	(void)cchShortName;
#endif
	return(FAILURE);
}

BOOL file_islink(const OEMCHAR *path) {

#if defined(_WINDOWS)
	DWORD attr = GetFileAttributesA(path);
	return((attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_REPARSE_POINT)) ? TRUE : FALSE);
#else
	struct stat sb;
	return((lstat(path, &sb) == 0 && S_ISLNK(sb.st_mode)) ? TRUE : FALSE);
#endif
}

BOOL file_infoislink(const FLINFO *fli, const OEMCHAR *path) {

	(void)fli;
	return(file_islink(path));
}

/* Whether another process holds this disk image open cannot be detected
 * portably (NP2 does not itself take an OS lock on open); always report
 * "not locked" so callers fall back to a generic open-error message. */
BOOL file_islocked(const OEMCHAR *path) {

	(void)path;
	return(FALSE);
}

BRESULT file_getinfo(const OEMCHAR *path, FLINFO *fli) {

#if defined(_WINDOWS)
	struct _stati64 sb;
	wchar_t wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
	if (_wstati64(wpath, &sb) != 0) {
#else
	struct stat sb;
	if (stat(path, &sb) != 0) {
#endif
		return(FAILURE);
	}
	if (fli != NULL) {
		memset(fli, 0, sizeof(*fli));
		fli->caps = FLICAPS_SIZE | FLICAPS_ATTR | FLICAPS_DATE | FLICAPS_TIME;
		fli->size = (UINT32)sb.st_size;
#if defined(_WINDOWS)
		if (sb.st_mode & _S_IFDIR)
			fli->attr |= FILEATTR_DIRECTORY;
		if (!(sb.st_mode & _S_IWRITE))
			fli->attr |= FILEATTR_READONLY;
#else
		if (S_ISDIR(sb.st_mode)) {
			fli->attr |= FILEATTR_DIRECTORY;
		}
		if (!(sb.st_mode & S_IWUSR)) {
			fli->attr |= FILEATTR_READONLY;
		}
#endif
		cnv_sttime(&sb.st_mtime, &fli->date, &fli->time);
		file_cpyname(fli->path, file_getname(path), sizeof(fli->path));
		fli->shortpath[0] = '\0';
	}
	return(SUCCESS);
}

short file_delete(const OEMCHAR *path) {

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
	return(_wremove(wpath));
#else
	return(remove(path));
#endif
}

short file_rename(const OEMCHAR *existpath, const OEMCHAR *newpath) {

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wepath[MAX_PATH];
	wchar_t	wnpath[MAX_PATH];
	codecnv_utf8toucs2(wepath, MAX_PATH, existpath, -1);
	codecnv_utf8toucs2(wnpath, MAX_PATH, newpath, -1);
	return((short)_wrename(wepath, wnpath));
#else
	return((short)rename(existpath, newpath));
#endif
}

short file_dircreate(const OEMCHAR *path) {

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
	return((short)_wmkdir(wpath));
#else
	return((short)mkdir(path, 0777));
#endif
}

short file_dirdelete(const OEMCHAR *path) {

#if defined(_WINDOWS) && defined(OSLANG_UTF8)
	wchar_t	wpath[MAX_PATH];
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
	return((short)_wrmdir(wpath));
#else
	return((short)rmdir(path));
#endif
}

/* カレントファイル操作 */
void file_setcd(const OEMCHAR *exepath) {

	file_cpyname(curpath, exepath, sizeof(curpath));
	curfilep = file_getname(curpath);
	*curfilep = '\0';
}

OEMCHAR *file_getcd(const OEMCHAR *path) {

	file_cpyname(curfilep, path, NELEMENTS(curpath) - (UINT)(curfilep - curpath));
	return(curpath);
}

FILEH file_open_c(const OEMCHAR *path) {

	file_cpyname(curfilep, path, NELEMENTS(curpath) - (UINT)(curfilep - curpath));
	return(file_open(curpath));
}

FILEH file_open_rb_c(const OEMCHAR *path) {

	file_cpyname(curfilep, path, NELEMENTS(curpath) - (UINT)(curfilep - curpath));
	return(file_open_rb(curpath));
}

FILEH file_create_c(const OEMCHAR *path) {

	file_cpyname(curfilep, path, NELEMENTS(curpath) - (UINT)(curfilep - curpath));
	return(file_create(curpath));
}

short file_delete_c(const OEMCHAR *path) {

	file_cpyname(curfilep, path, NELEMENTS(curpath) - (UINT)(curfilep - curpath));
	return(file_delete(curpath));
}

short file_attr_c(const OEMCHAR *path) {

	file_cpyname(curfilep, path, NELEMENTS(curpath) - (UINT)(curfilep - curpath));
	return(file_attr_c(curpath));
}

#if defined(_WINDOWS)
static BRESULT cnvdatetime(FILETIME *file, DOSDATE *dosdate, DOSTIME *dostime) {

	FILETIME	localtime;
	SYSTEMTIME	systime;

	if ((FileTimeToLocalFileTime(file, &localtime) == 0) ||
		(FileTimeToSystemTime(&localtime, &systime) == 0)) {
		return(FAILURE);
	}
	if (dosdate) {
		dosdate->year = (UINT16)systime.wYear;
		dosdate->month = (UINT8)systime.wMonth;
		dosdate->day = (UINT8)systime.wDay;
	}
	if (dostime) {
		dostime->hour = (UINT8)systime.wHour;
		dostime->minute = (UINT8)systime.wMinute;
		dostime->second = (UINT8)systime.wSecond;
	}
	return(SUCCESS);
}

static BRESULT setflist(WIN32_FIND_DATAW *w32fd, FLINFO *fli) {
	if ((w32fd->dwFileAttributes & FILEATTR_DIRECTORY) &&
	    (!wcscmp(w32fd->cFileName, L".") || !wcscmp(w32fd->cFileName, L".."))) {
		return(FAILURE);
	}
	fli->caps = FLICAPS_SIZE | FLICAPS_ATTR;
	fli->size = w32fd->nFileSizeLow;
	fli->attr = w32fd->dwFileAttributes;
	if (cnvdatetime(&w32fd->ftLastWriteTime, &fli->date, &fli->time)
																== SUCCESS) {
		fli->caps |= FLICAPS_DATE | FLICAPS_TIME;
	}
	codecnv_ucs2toutf8(fli->path, MAX_PATH, w32fd->cFileName, -1);
	return(SUCCESS);
}

FLISTH file_list1st(const OEMCHAR *dir, FLINFO *fli) {

	OEMCHAR			path[MAX_PATH];
	wchar_t			wpath[MAX_PATH];
	HANDLE			hdl;
	WIN32_FIND_DATAW w32fd;

	file_cpyname(path, dir, sizeof(path));
	file_setseparator(path, sizeof(path));
	file_catname(path, "*.*", sizeof(path));
	codecnv_utf8toucs2(wpath, MAX_PATH, path, -1);
	hdl = FindFirstFileW(wpath, &w32fd);
	if (hdl != INVALID_HANDLE_VALUE) {
		do {
			if (setflist(&w32fd, fli) == SUCCESS) {
				return(hdl);
			}
		} while(FindNextFileW(hdl, &w32fd));
		FindClose(hdl);
	}
	return(FLISTH_INVALID);
}

BRESULT file_listnext(FLISTH hdl, FLINFO *fli) {

	WIN32_FIND_DATAW w32fd;

	while(FindNextFileW(hdl, &w32fd)) {
		if (setflist(&w32fd, fli) == SUCCESS) {
			return(SUCCESS);
		}
	}
	return(FAILURE);
}

void file_listclose(FLISTH hdl) {

	FindClose(hdl);
}
#else
FLISTH file_list1st(const OEMCHAR *dir, FLINFO *fli) {
	FLISTH ret;

	ret = (FLISTH)malloc(sizeof(_FLISTH));
	if (ret == NULL) {
		return FLISTH_INVALID;
	}
	milstr_ncpy(ret->path, dir, sizeof(ret->path));
	file_setseparator(ret->path, sizeof(ret->path));

	ret->hdl = opendir(dir);
	if (ret->hdl == NULL) {
		free(ret);
		return FLISTH_INVALID;
	}
	if (file_listnext(ret, fli) == SUCCESS) {
		return (FLISTH)ret;
	}
	closedir(ret->hdl);
	free(ret);
	return FLISTH_INVALID;
}

BRESULT file_listnext(FLISTH hdl, FLINFO *fli) {

	OEMCHAR buf[MAX_PATH];

struct dirent	*de;
struct stat		sb;

	de = readdir((DIR *)hdl->hdl);
	if (de == NULL) {
		return(FAILURE);
	}
	if (fli) {
		memset(fli, 0, sizeof(*fli));
		fli->caps = FLICAPS_ATTR;
		fli->attr = (de->d_type & DT_DIR) ? FILEATTR_DIRECTORY : 0;

        milstr_ncpy(buf, hdl->path, sizeof(buf));
        milstr_ncat(buf, de->d_name, sizeof(buf));
		if (stat(buf, &sb) == 0) {
			fli->caps |= FLICAPS_SIZE;
			fli->size = (UINT)sb.st_size;
			if (S_ISDIR(sb.st_mode)) {
				fli->attr |= FILEATTR_DIRECTORY;
			}
			if (!(sb.st_mode & S_IWUSR)) {
				fli->attr |= FILEATTR_READONLY;
			}
			if (cnv_sttime(&sb.st_mtime, &fli->date, &fli->time) == SUCCESS) {
				fli->caps |= FLICAPS_DATE | FLICAPS_TIME;
			}
		}
		milstr_ncpy(fli->path, de->d_name, sizeof(fli->path));
	}
	return(SUCCESS);
}

void file_listclose(FLISTH hdl) {

	if(hdl) {
		closedir((DIR *)hdl->hdl);
		free(hdl);
	}
}
#endif

void file_catname(OEMCHAR *path, const OEMCHAR *name, int maxlen) {

	int		csize;

	while(maxlen > 0) {
		if (*path == '\0') {
			break;
		}
		path++;
		maxlen--;
	}
	file_cpyname(path, name, maxlen);
	while((csize = milstr_charsize(path)) != 0) {
		if ((csize == 1) && (*path == OEMPATHDIVC)) {
			*path = OEMPATHDIVC;
		}
		path += csize;
	}
}

OEMCHAR *file_getname(const OEMCHAR *path) {

const OEMCHAR	*ret;
	int		csize;

	ret = path;
	while((csize = milstr_charsize(path)) != 0) {
		if ((csize == 1) && (*path == OEMPATHDIVC)) {
			ret = path + 1;
		}
		path += csize;
	}
	return((OEMCHAR *)ret);
}

void file_cutname(OEMCHAR *path) {

	OEMCHAR	*p;

	p = file_getname(path);
	*p = '\0';
}

OEMCHAR *file_getext(const OEMCHAR *path) {

const OEMCHAR	*p;
const OEMCHAR	*q;

	p = file_getname(path);
	q = NULL;
	while(*p != '\0') {
		if (*p == '.') {
			q = p + 1;
		}
		p++;
	}
	if (q == NULL) {
		q = p;
	}
	return((OEMCHAR *)q);
}

void file_cutext(OEMCHAR *path) {

	OEMCHAR	*p;
	OEMCHAR	*q;

	p = file_getname(path);
	q = NULL;
	while(*p != '\0') {
		if (*p == '.') {
			q = p;
		}
		p++;
	}
	if (q != NULL) {
		*q = '\0';
	}
}

void file_cutseparator(OEMCHAR *path) {

	int		pos;

	pos = (int)strlen(path) - 1;
	if ((pos > 0) &&							// 2文字以上でー
		(path[pos] == OEMPATHDIVC) &&					// ケツが \ or / でー
		((pos != 1) || (path[0] != '.'))) {		// './' ではなかったら
		path[pos] = '\0';
	}
}

void file_setseparator(OEMCHAR *path, int maxlen) {

	int		pos;

	pos = (int)OEMSTRNLEN(path, maxlen);
	if ((pos) && (path[pos-1] != OEMPATHDIVC) && ((pos + 2) < maxlen)) {
		path[pos++] = OEMPATHDIVC;
		path[pos] = '\0';
	}
}
