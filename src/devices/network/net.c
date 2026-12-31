/**
 * @file	net.c
 * @brief	Virtual LAN Interface
 *
 * @author	$Author: SimK $
 */

#include	<compiler.h>
#if defined(_WINDOWS)
#include	<io.h>
#else
#include	<unistd.h>
#endif
#include	<common/codecnv/codecnv.h>

//#define TRACEOUT(a) printf(a);printf("\n");
#define TRACEOUT(a)

#if defined(SUPPORT_NET)

#include	<pccore.h>
#include	<devices/network/net.h>
#ifdef SUPPORT_LGY98
#include	<devices/network/lgy98.h>
#endif

#if defined(_WINDOWS)
#include <winioctl.h>
#include <tchar.h>

#pragma warning(disable: 4996)
#pragma comment(lib, "Advapi32.lib")

#define DEVICE_PATH_FMT "\\\\.\\Global\\%s.tap"

#define TAP_CONTROL_CODE(request,method) \
  CTL_CODE (FILE_DEVICE_UNKNOWN, request, method, FILE_ANY_ACCESS)
 
#define TAP_IOCTL_SET_MEDIA_STATUS \
  TAP_CONTROL_CODE (6, METHOD_BUFFERED)

#else

#include <errno.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <fcntl.h>

#if defined(__APPLE__)
#include <sys/kern_control.h>
#include <net/if.h>
#include <net/if_utun.h>
#elif defined(__FreeBSD__)
#include <net/if.h>
#include <net/if_tun.h>
#else
#include <linux/if.h>
#include <linux/if_tun.h>
#include <linux/if_ether.h>	/* struct ethhdr */
#endif

#endif // defined(_WINDOWS)

#include <runtime/np2_thread.h>
#include <runtime/np2_waitqueue.h>
#include <SDL3/SDL_atomic.h>

#define NET_BUFLEN (16 * 1024)
#define NET_ARYLEN 128

NP2NET np2net;
static NP2_Thread_t reader, writer;
static SDL_AtomicInt stopping;
static NP2_WaitQueue_t *available, *pending, *received;
static int tap_enabled;
static OEMCHAR tap_name[MAX_PATH];

/* Each packet slot belongs to one queue or to the thread using it. */
typedef struct {
	UINT8 data[NET_BUFLEN];
	int size;
} Packet;

static Packet packets[NET_ARYLEN];

#if defined(_WINDOWS)
static char *GetNetWorkDeviceGuid(const char *, char *, DWORD);
static HANDLE tap = INVALID_HANDLE_VALUE;
static HANDLE read_event, write_event, stop_event;

static int set_media_status(ULONG status) {
	DWORD bytes;
	OVERLAPPED op = {0};
	op.hEvent = read_event;
	ResetEvent(op.hEvent);
	if (DeviceIoControl(tap, TAP_IOCTL_SET_MEDIA_STATUS, &status, sizeof(status), &status,
	                    sizeof(status), &bytes, &op))
		return 1;
	return GetLastError() == ERROR_IO_PENDING && GetOverlappedResult(tap, &op, &bytes, TRUE);
}

static int open_device(void) {
	char name[MAX_PATH * 3] = "TAP1";
	char guid[MAX_PATH];
	char path[MAX_PATH + 32];
	if (*tap_name) {
#if defined(_UNICODE) && !defined(USE_SDL)
		codecnv_ucs2toutf8(name, sizeof(name), (const UINT16 *)tap_name, -1);
#else
		strcpy(name, tap_name);
#endif
	}
	if (!GetNetWorkDeviceGuid(name, guid, sizeof(guid)))
		return 0;
	sprintf(path, DEVICE_PATH_FMT, guid);
	tap = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, 0, NULL, OPEN_EXISTING,
	                  FILE_ATTRIBUTE_SYSTEM | FILE_FLAG_OVERLAPPED, NULL);
	if (tap == INVALID_HANDLE_VALUE)
		return 0;
	read_event = CreateEvent(NULL, TRUE, FALSE, NULL);
	write_event = CreateEvent(NULL, TRUE, FALSE, NULL);
	stop_event = CreateEvent(NULL, TRUE, FALSE, NULL);
	return read_event && write_event && stop_event && set_media_status(TRUE);
}

static void close_device(void) {
	if (tap != INVALID_HANDLE_VALUE) {
		if (read_event)
			set_media_status(FALSE);
		CloseHandle(tap);
		tap = INVALID_HANDLE_VALUE;
	}
	if (read_event)
		CloseHandle(read_event);
	if (write_event)
		CloseHandle(write_event);
	if (stop_event)
		CloseHandle(stop_event);
	read_event = write_event = stop_event = NULL;
}

static int transfer(int sending, UINT8 *data, int size) {
	OVERLAPPED op = {0};
	DWORD bytes = 0;
	HANDLE events[2];
	BOOL done;
	op.hEvent = sending ? write_event : read_event;
	ResetEvent(op.hEvent);
	done =
	    sending ? WriteFile(tap, data, size, &bytes, &op) : ReadFile(tap, data, size, &bytes, &op);
	if (done)
		return (int)bytes;
	if (GetLastError() != ERROR_IO_PENDING)
		return -1;
	events[0] = stop_event;
	events[1] = op.hEvent;
	if (WaitForMultipleObjects(2, events, FALSE, sending ? 3000 : INFINITE) != WAIT_OBJECT_0 + 1) {
		/* Cancel from the issuing thread and keep its buffer alive through completion. */
		CancelIo(tap);
		GetOverlappedResult(tap, &op, &bytes, TRUE);
		return -1;
	}
	return GetOverlappedResult(tap, &op, &bytes, FALSE) ? (int)bytes : -1;
}
#else
static int tap = -1;

static int open_device(void) {
#if defined(__APPLE__) || defined(__FreeBSD__)
	tap = open("/dev/tap0", O_RDWR | O_NONBLOCK);
	return tap >= 0;
#else
	struct ifreq ifr;
	tap = open("/dev/net/tun", O_RDWR | O_NONBLOCK);
	if (tap < 0)
		return 0;
	memset(&ifr, 0, sizeof(ifr));
	ifr.ifr_flags = IFF_TAP | IFF_NO_PI;
	strcpy(ifr.ifr_name, "tap%d");
	return ioctl(tap, TUNSETIFF, &ifr) == 0;
#endif
}

static void close_device(void) {
	if (tap >= 0)
		close(tap);
	tap = -1;
}

static int transfer(int sending, UINT8 *data, int size) {
	struct pollfd fd;
	fd.fd = tap;
	fd.events = sending ? POLLOUT : POLLIN;
	while (!SDL_GetAtomicInt(&stopping)) {
		int ready = poll(&fd, 1, 50);
		ssize_t bytes;
		if (!ready || (ready < 0 && errno == EINTR))
			continue;
		if (ready < 0 || !(fd.revents & fd.events))
			return -1;
		bytes = sending ? write(tap, data, size) : read(tap, data, size);
		if (bytes < 0 && (errno == EAGAIN || errno == EINTR))
			continue;
		return (int)bytes;
	}
	return -1;
}
#endif

static void send_packet(const UINT8 *data, int size) {
	int slot;
	if (!available || SDL_GetAtomicInt(&stopping) || size <= 0 || size > NET_BUFLEN ||
	    !NP2_WaitQueue_RingInt_Shift(available, &slot))
		return;
	memcpy(packets[slot].data, data, size);
	packets[slot].size = size;
	if (!NP2_WaitQueue_RingInt_Append(pending, slot))
		NP2_WaitQueue_RingInt_Append(available, slot);
}

static void discard_packet(const UINT8 *data, int size) {
	(void)data;
	(void)size;
}

static void wake_workers(void) {
	if (pending)
		NP2_WaitQueue_Close(pending);
#if defined(_WINDOWS)
	if (stop_event)
		SetEvent(stop_event);
#endif
}

static void transfer_failed(const char *operation) {
	if (!SDL_SetAtomicInt(&stopping, 1)) {
		fprintf(stderr, "TAP network %s failed\n", operation);
		wake_workers();
	}
}

static void *write_packets(void *arg) {
	int slot;
	(void)arg;
	while (NP2_WaitQueue_RingInt_Shift_Wait(pending, &slot)) {
		if (SDL_GetAtomicInt(&stopping))
			break;
		if (transfer(1, packets[slot].data, packets[slot].size) != packets[slot].size) {
			transfer_failed("write");
			break;
		}
		NP2_WaitQueue_RingInt_Append(available, slot);
	}
	return NULL;
}

static void *read_packets(void *arg) {
	Packet *packet = NULL;
	(void)arg;
	while (!SDL_GetAtomicInt(&stopping)) {
		if (!packet)
			packet = malloc(sizeof(*packet));
		if (!packet) {
			transfer_failed("buffer allocation");
			break;
		}
		packet->size = transfer(0, packet->data, sizeof(packet->data));
		if (SDL_GetAtomicInt(&stopping))
			break;
		if (packet->size <= 0) {
			transfer_failed("read");
			break;
		}
		/* A full queue drops this frame and reuses its storage. */
		if (NP2_WaitQueue_Append(received, packet))
			packet = NULL;
	}
	free(packet);
	return NULL;
}

/* Only the emulation thread may update the NIC registers and raise interrupts. */
void np2net_poll(void) {
	void *item;
	if (received && NP2_WaitQueue_Shift(received, &item)) {
		Packet *packet = item;
		np2net.recieve_packet(packet->data, packet->size);
		free(packet);
	}
}

static void stop_workers(void) {
	SDL_SetAtomicInt(&stopping, 1);
	wake_workers();
	NP2_Thread_Wait(&reader, NULL);
	NP2_Thread_Wait(&writer, NULL);
	NP2_WaitQueue_Destroy(received);
	NP2_WaitQueue_Destroy(pending);
	NP2_WaitQueue_Destroy(available);
	received = pending = available = NULL;
	close_device();
}

void np2net_init(void) {
	np2net.send_packet = send_packet;
	np2net.recieve_packet = discard_packet;
}

void np2net_reset(const NP2CFG *config) {
	stop_workers();
#if defined(SUPPORT_LGY98)
	tap_enabled = config->uselgy98;
#endif
	memcpy(tap_name, config->np2nettap, sizeof(tap_name));
	tap_name[MAX_PATH - 1] = 0;
}

void np2net_bind(void) {
	int i;
	if (!tap_enabled || reader)
		return;
	if (!open_device()) {
		fprintf(stderr, "Cannot open TAP network device\n");
		stop_workers();
		return;
	}
	available = NP2_WaitQueue_RingInt_Create(NET_ARYLEN);
	pending = NP2_WaitQueue_RingInt_Create(NET_ARYLEN);
	received = NP2_WaitQueue_Ring_Create(NET_ARYLEN);
	if (!available || !pending || !received)
		goto failed;
	for (i = 0; i < NET_ARYLEN; i++)
		NP2_WaitQueue_RingInt_Append(available, i);
	SDL_SetAtomicInt(&stopping, 0);
	if (NP2_Thread_Create(&writer, write_packets, NULL) &&
	    NP2_Thread_Create(&reader, read_packets, NULL))
		return;
failed:
	fprintf(stderr, "Cannot initialize TAP network workers\n");
	stop_workers();
}

void np2net_shutdown(void) {
	stop_workers();
#ifdef SUPPORT_LGY98
	lgy98_shutdown();
#endif
}

#if defined(_WINDOWS)
// 参考文献: http://dsas.blog.klab.org/archives/51012690.html

// ネットワークデバイス表示名からデバイス GUID 文字列を検索
static char *GetNetWorkDeviceGuid(const char *pDisplayName, char *pszBuf, DWORD cbBuf) {
	const wchar_t *SUBKEY = L"SYSTEM\\CurrentControlSet\\Control\\Network";

#define BUFSZ 256
	// HKLM\SYSTEM\\CurrentControlSet\\Control\\Network\{id1]\{id2}\Connection\Name が
	// ネットワークデバイス名（ユニーク）の格納されたエントリであり、
	// {id2} がこのデバイスの GUID である

	HKEY hKey1, hKey2, hKey3;
	LONG nResult;
	DWORD dwIdx1, dwIdx2;
	wchar_t szData[MAX_PATH];
	wchar_t displayName[MAX_PATH];
	wchar_t pKeyName1[BUFSZ], pKeyName2[BUFSZ], pKeyName3[BUFSZ], pKeyName4[BUFSZ];

	DWORD dwSize, dwType = REG_SZ;
	BOOL bDone = FALSE;
	FILETIME ft;

	if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, pDisplayName, -1, displayName,
	                         MAX_PATH))
		return NULL;
	hKey1 = hKey2 = hKey3 = NULL;

	// 主キーのオープン
	nResult = RegOpenKeyExW(HKEY_LOCAL_MACHINE, SUBKEY, 0, KEY_READ, &hKey1);
	if (nResult != ERROR_SUCCESS) {
		return NULL;
	}
	dwIdx1 = 0;
	while (bDone != TRUE) { // {id1} を列挙するループ

		dwSize = BUFSZ;
		nResult = RegEnumKeyExW(hKey1, dwIdx1++, pKeyName1, &dwSize, NULL, NULL, NULL, &ft);
		if (nResult == ERROR_NO_MORE_ITEMS) {
			break;
		}
		if (nResult != ERROR_SUCCESS)
			continue;

		// SUBKEY\{id1} キーをオープン
		swprintf(pKeyName2, BUFSZ, L"%ls\\%ls", SUBKEY, pKeyName1);
		nResult = RegOpenKeyExW(HKEY_LOCAL_MACHINE, pKeyName2, 0, KEY_READ, &hKey2);
		if (nResult != ERROR_SUCCESS) {
			continue;
		}
		dwIdx2 = 0;
		while (1) { // {id2} を列挙するループ
			dwSize = BUFSZ;
			nResult = RegEnumKeyExW(hKey2, dwIdx2++, pKeyName3, &dwSize, NULL, NULL, NULL, &ft);
			if (nResult == ERROR_NO_MORE_ITEMS) {
				break;
			}

			if (nResult != ERROR_SUCCESS) {
				continue;
			}

			// SUBKEY\{id1}\{id2]\Connection キーをオープン
			swprintf(pKeyName4, BUFSZ, L"%ls\\%ls\\%ls", pKeyName2, pKeyName3, L"Connection");
			nResult = RegOpenKeyExW(HKEY_LOCAL_MACHINE, pKeyName4, 0, KEY_READ, &hKey3);
			if (nResult != ERROR_SUCCESS) {
				continue;
			}

			// SUBKEY\{id1}\{id2]\Connection\Name 値を取得
			dwSize = sizeof(szData);
			nResult = RegQueryValueExW(hKey3, L"Name", 0, &dwType, (LPBYTE)szData, &dwSize);

			if (nResult == ERROR_SUCCESS) {
				szData[MAX_PATH - 1] = 0;
				if (dwType == REG_SZ && _wcsicmp(szData, displayName) == 0) {
					codecnv_ucs2toutf8(pszBuf, cbBuf, (const UINT16 *)pKeyName3, -1);
					bDone = TRUE;
					break;
				}
			}
			RegCloseKey(hKey3);
			hKey3 = NULL;
		}
		RegCloseKey(hKey2);
		hKey2 = NULL;
	}

	if (hKey1) {
		RegCloseKey(hKey1);
	}
	if (hKey2) {
		RegCloseKey(hKey2);
	}
	if (hKey3) {
		RegCloseKey(hKey3);
	}

	// GUID を発見できず
	if (bDone != TRUE) {
		return NULL;
	}
	return pszBuf;
}
#endif // defined(NP2_WIN)

#endif /* SUPPORT_NET */
