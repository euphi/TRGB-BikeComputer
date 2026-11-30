/*
 * LogPushCore.cpp -- see LogPushCore.h.
 */

#include "LogPushCore.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

namespace PushCore {

static bool startsWith(const char* s, const char* prefix) {
	return strncmp(s, prefix, strlen(prefix)) == 0;
}

static const char* afterScheme(const char* url) {
	if (startsWith(url, "https://")) return url + 8;
	if (startsWith(url, "http://")) return url + 7;
	return nullptr;
}

bool validUrl(const char* url) {
	if (!url) return false;
	const size_t len = strlen(url);
	if (len > URL_MAX) return false;
	const char* host = afterScheme(url);
	if (!host || !*host || *host == '/') return false;
	const char* slash = strchr(host, '/');
	if (memchr(host, '@', slash ? static_cast<size_t>(slash - host) : strlen(host))) return false;	// user:password@ ends up in logs and pages
	if (strstr(host, "/public.php/")) return false;		// the share token as user or in the path: use the /s/ link
	if (strstr(url, MASKED)) return false;					// a masked URL copied back from the page or the CLI
	for (const char* p = url; *p; p++) {
		const unsigned char c = static_cast<unsigned char>(*p);
		if (c <= ' ' || c >= 0x7f || c == '"' || c == '\'' || c == '<' || c == '>' || c == '?' || c == '#' || c == '\\') return false;
	}
	return true;
}

bool isHttps(const char* url) {
	return url && startsWith(url, "https://");
}

static bool wordChar(char c) {
	return isalnum(static_cast<unsigned char>(c)) || c == '_';
}

bool validDay(const char* day) {
	if (!day) return false;
	const size_t len = strlen(day);
	if (len < 1 || len > 16 || strcmp(day, "CUR") == 0) return false;
	for (size_t i = 0; i < len; i++) {
		if (!wordChar(day[i])) return false;
	}
	return true;
}

// sdlayout.py: ^[A-Za-z][A-Za-z0-9_]{0,31}\.[A-Za-z0-9]{1,4}$
bool pushable(const char* name, uint32_t size) {
	if (!name || size == 0) return false;
	if (!isalpha(static_cast<unsigned char>(name[0])) || name[0] == 'x') return false;
	const char* dot = strchr(name, '.');
	if (!dot || dot - name > 32) return false;
	for (const char* p = name + 1; p < dot; p++) {
		if (!wordChar(*p)) return false;
	}
	const size_t ext = strlen(dot + 1);
	if (ext < 1 || ext > 4) return false;
	for (const char* p = dot + 1; *p; p++) {
		if (!isalnum(static_cast<unsigned char>(*p))) return false;
	}
	return true;
}

bool relPath(const char* day, const char* name, char* out, size_t len) {
	const size_t cap = len < REL_MAX + 1 ? len : REL_MAX + 1;
	const int w = (day && *day) ? snprintf(out, cap, "%s/%s", day, name) : snprintf(out, cap, "%s", name);
	return w > 0 && static_cast<size_t>(w) < cap;
}

bool joinUrl(const char* base, const char* rel, char* out, size_t len) {
	size_t baseLen = strlen(base);
	while (baseLen && base[baseLen - 1] == '/') baseLen--;
	const int w = snprintf(out, len, "%.*s/%s", static_cast<int>(baseLen), base, rel);
	return w > 0 && static_cast<size_t>(w) < len;
}

bool parentUrl(const char* url, char* out, size_t len) {
	const char* host = afterScheme(url);
	if (!host) return false;
	size_t end = strlen(url);
	while (end && url[end - 1] == '/') end--;		// "…/b/" is the same folder as "…/b"
	const char* slash = nullptr;
	for (const char* p = url + end; p > host; p--) {
		if (p[-1] == '/') {slash = p - 1; break;}
	}
	if (!slash || slash < host) return false;			// only the host is left
	const size_t n = static_cast<size_t>(slash - url);
	if (n + 1 > len) return false;
	memcpy(out, url, n);
	out[n] = 0;
	return true;
}

bool shareLink(const char* url, char* davBase, size_t baseLen, char* token, size_t tokenLen) {
	const char* host = afterScheme(url);
	if (!host) return false;
	const char* s = strstr(host, "/s/");
	if (!s) return false;
	const char* tok = s + 3;
	size_t n = 0;
	while (isalnum(static_cast<unsigned char>(tok[n]))) n++;
	if (n == 0 || n > TOKEN_MAX || n + 1 > tokenLen) return false;
	if (tok[n] && !(tok[n] == '/' && tok[n + 1] == 0)) return false;	// something after the token
	size_t prefix = static_cast<size_t>(s - url);
	static const char INDEX[] = "/index.php";
	const size_t il = sizeof(INDEX) - 1;
	if (prefix >= il && strncmp(url + prefix - il, INDEX, il) == 0) prefix -= il;
	const int w = snprintf(davBase, baseLen, "%.*s/public.php/webdav", static_cast<int>(prefix), url);
	if (w <= 0 || static_cast<size_t>(w) >= baseLen) return false;
	memcpy(token, tok, n);
	token[n] = 0;
	return true;
}

// Where a stored URL carries a share token: from "/s/" or "/public.php/dav/files/" on (validUrl()
// refuses the second one and a userinfo now, but an older setting may still have them). Everything
// behind the marker is masked, not just the alphanumerics: Nextcloud takes custom tokens ("my-link").
static const char* tokenAt(const char* rest) {
	const char* s = strstr(rest, "/s/");
	const char* d = strstr(rest, "/public.php/dav/files/");
	if (d) d += strlen("/public.php/dav/files/") ;
	if (s) s += 3;
	if (s && d) return s < d ? s : d;
	return s ? s : d;
}

void maskUrl(const char* url, char* out, size_t len) {
	if (!len) return;
	if (!url || !*url) {					// no target: nothing to hide
		out[0] = 0;
		return;
	}
	const char* host = afterScheme(url);
	if (!host) {
		snprintf(out, len, "%s", MASKED);	// not a URL we accept: show nothing of it
		return;
	}
	const char* slash = strchr(host, '/');
	const size_t authLen = slash ? static_cast<size_t>(slash - host) : strlen(host);
	const char* at = nullptr;				// the last '@' of the authority: "a:b@c@host" has the host behind it
	for (size_t i = 0; i < authLen; i++) {
		if (host[i] == '@') at = host + i;
	}
	const char* rest = at ? at + 1 : host;
	const char* tok = tokenAt(rest);
	// scheme:// [***@] host/path [***]
	snprintf(out, len, "%.*s%s%.*s%s", static_cast<int>(host - url), url, at ? "***@" : "",
	         static_cast<int>(tok ? tok - rest : strlen(rest)), rest, tok ? MASKED : "");
}

bool userIsSecret(const char* url) {
	return url && strstr(url, "/public.php/") != nullptr;		// there the Basic auth user is the share token
}

static void copyStr(char* dst, size_t cap, const char* src) {
	snprintf(dst, cap, "%s", src);
}

void applyConfig(Blob& cfg, const ConfigForm& f) {
	const bool oldUserSecret = userIsSecret(cfg.url);		// the user of the stored target is a share token
	const bool targetChanged = f.clearUrl || (f.url[0] && strcmp(f.url, cfg.url) != 0);
	if (f.clearUrl) {
		cfg.url[0] = 0;
		cfg.user[0] = 0;
		cfg.secret[0] = 0;
	} else if (targetChanged) {
		copyStr(cfg.url, sizeof(cfg.url), f.url);
		cfg.secret[0] = 0;
	}
	cfg.enabled = f.enabled && cfg.url[0] ? 1 : 0;
	if (f.clearUrl) {
		// the user went with the target above
	} else if (strcmp(f.user, MASKED) == 0) {
		// The page's stand-in for a token user: "keep" only while the target is the same one. A
		// token must not move to another target (or stay behind after the target is gone).
		if (oldUserSecret && targetChanged) cfg.user[0] = 0;
	} else {
		if (strcmp(f.user, cfg.user) != 0) cfg.secret[0] = 0;	// the password belongs to the user it was entered for
		copyStr(cfg.user, sizeof(cfg.user), f.user);
	}
	if (f.clearSecret) cfg.secret[0] = 0;
	else if (f.secret[0]) copyStr(cfg.secret, sizeof(cfg.secret), f.secret);
}

bool dropName(const char* host, const char* day, const char* name, char* out, size_t len) {
	const int w = snprintf(out, len, "%s~%s~%s", host, day ? day : "", name);
	return w > 0 && static_cast<size_t>(w) < len;
}

// --- Manifest ---------------------------------------------------------------------------

void Manifest::attach(Entry* mem, size_t capacity) {
	e = mem;
	cap = mem ? capacity : 0;
	n = 0;
}

size_t Manifest::lowerBound(const char* path) const {
	size_t lo = 0, hi = n;
	while (lo < hi) {
		const size_t mid = (lo + hi) / 2;
		if (strcmp(e[mid].path, path) < 0) lo = mid + 1;
		else hi = mid;
	}
	return lo;
}

int Manifest::find(const char* path) const {
	const size_t i = lowerBound(path);
	return (i < n && strcmp(e[i].path, path) == 0) ? static_cast<int>(i) : -1;
}

bool Manifest::set(const char* path, uint32_t size, bool seen) {
	if (!path || !*path || strlen(path) > REL_MAX) return false;
	const size_t i = lowerBound(path);
	if (i < n && strcmp(e[i].path, path) == 0) {
		e[i].size = size;
		if (seen) e[i].seen = 1;
		return true;
	}
	if (n >= cap) return false;
	memmove(&e[i + 1], &e[i], (n - i) * sizeof(Entry));
	memset(&e[i], 0, sizeof(Entry));
	strcpy(e[i].path, path);
	e[i].size = size;
	e[i].seen = seen ? 1 : 0;
	n++;
	return true;
}

bool Manifest::splitLine(const char* line, char* path, size_t pathLen, uint32_t& size) {
	if (!line || !path || pathLen == 0) return false;
	const char* sp = strchr(line, ' ');
	if (!sp || sp == line || static_cast<size_t>(sp - line) > REL_MAX || static_cast<size_t>(sp - line) >= pathLen) return false;
	if (!isdigit(static_cast<unsigned char>(sp[1]))) return false;
	char* end = nullptr;
	const unsigned long long v = strtoull(sp + 1, &end, 10);
	while (*end == '\r' || *end == '\n') end++;
	if (*end || v > 0xFFFFFFFFull) return false;
	memcpy(path, line, sp - line);
	path[sp - line] = 0;
	size = static_cast<uint32_t>(v);
	return true;
}

bool Manifest::parseLine(const char* line) {
	char path[REL_MAX + 1];
	uint32_t size;
	return splitLine(line, path, sizeof(path), size) && set(path, size);
}

bool Manifest::has(const char* path, uint32_t size) const {
	const int i = find(path);
	return i >= 0 && e[i].size == size;
}

void Manifest::clearSeen() {
	for (size_t i = 0; i < n; i++) e[i].seen = 0;
}

bool havePath(const char* path, uint32_t size) {
	if (!path || !*path || strlen(path) > REL_MAX) return false;
	const char* slash = strchr(path, '/');
	if (!slash) return pushable(path, size);
	if (strchr(slash + 1, '/')) return false;
	char day[REL_MAX + 1];
	memcpy(day, path, slash - path);
	day[slash - path] = 0;
	return validDay(day) && pushable(slash + 1, size);
}

bool parseHold(const char* text, uint32_t& seconds) {
	if (!text || !*text || strlen(text) > 4) return false;
	uint32_t v = 0;
	for (const char* p = text; *p; p++) {
		if (!isdigit(static_cast<unsigned char>(*p))) return false;
		v = v * 10 + static_cast<uint32_t>(*p - '0');
	}
	if (v > HOLD_MAX_S) return false;
	seconds = v;
	return true;
}

size_t Manifest::formatLine(const char* path, uint32_t size, char* out, size_t len) {
	const int w = snprintf(out, len, "%s %lu\n", path, static_cast<unsigned long>(size));
	return (w > 0 && static_cast<size_t>(w) < len) ? static_cast<size_t>(w) : 0;
}

bool Manifest::needsPush(const char* path, uint32_t size) {
	const int i = find(path);
	if (i < 0) return true;
	e[i].seen = 1;
	return e[i].size != size;
}

size_t Manifest::seenCount() const {
	size_t s = 0;
	for (size_t i = 0; i < n; i++) s += e[i].seen;
	return s;
}

bool Manifest::needsCompaction(size_t fileLines) const {
	return fileLines >= seenCount() + COMPACT_SLACK;
}

}	// namespace PushCore
