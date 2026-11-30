/*
 * LogPushCore.h
 *
 * The pure part of the log push (LogPush.h): configuration blob, URL building and the manifest
 * of what has been uploaded -- no Arduino, no SD, no network. Host test:
 * test/native_logpush/logpush_test.cpp.
 *
 * The push is the counterpart of the log service's pull for a bike computer that is parked
 * outside the home WiFi: whenever it is online it uploads every finished session file it has
 * not uploaded yet with a plain WebDAV PUT to
 *
 *   <base URL>/<day>/<name>          e.g. .../Push-Inbox/TRGB-FL/20261018/L_143012.bin
 *   <base URL>/<name>                files directly in /BIKECOMP (old layout)
 *
 * -- the same relative paths the pull uses (/log/<day>/<name>). The base URL is a folder on a
 * Nextcloud (the log service collects it from there, doc/LOGSERVICE.md "Push") or the service's
 * own upload endpoint .../api/v1/devices/<device>/files.
 *
 * The manifest (one line "<path> <size>" per uploaded file, on the SD card) is what makes this
 * cheap: a file is uploaded again only if its size changed (LogSessions renews I_ files when the
 * summary format changes). It is kept sorted in memory for the lookups; the caller provides the
 * memory (PSRAM on the device).
 */

#pragma once

#include <stddef.h>
#include <stdint.h>

namespace PushCore {

constexpr size_t URL_MAX = 200;
constexpr size_t USER_MAX = 64;
constexpr size_t SECRET_MAX = 128;		// Nextcloud app password, or a bearer token of the log service
constexpr size_t REL_MAX = 47;			// "<day>/<name>" -- sdlayout.py: day <= 16, name <= 37

// What goes into the NVS. Bump `version` if a field moves.
struct Blob {
	uint8_t version;
	uint8_t enabled;
	uint8_t reserved[2];
	char url[URL_MAX + 1];
	char user[USER_MAX + 1];			// empty + secret = "Authorization: Bearer <secret>"
	char secret[SECRET_MAX + 1];		// never logged, never sent to a client
};
constexpr uint8_t BLOB_VERSION = 1;

// http:// or https://, a host, no whitespace, quotes, '<>', query or fragment, no "user:pw@" and
// no "/public.php/", no "***" (a share token goes in as the /s/ link only, see maskUrl()).
bool validUrl(const char* url);
bool isHttps(const char* url);
// A day directory the push takes: [A-Za-z0-9_]{1,16}, not the working directory "CUR".
bool validDay(const char* day);
// A file the push takes: sdlayout.py's name pattern, not hidden ('x...'), not empty.
bool pushable(const char* name, uint32_t size);

// "<day>/<name>", or "<name>" for an empty day. false if it does not fit REL_MAX.
bool relPath(const char* day, const char* name, char* out, size_t len);
// "<base>/<rel>"; a trailing '/' of the base is dropped. false if it does not fit `len`.
bool joinUrl(const char* base, const char* rel, char* out, size_t len);
// The URL one path segment up: "https://h/a/b/" -> "https://h/a". false at the host itself.
bool parentUrl(const char* url, char* out, size_t len);

// Nextcloud share link ("upload link", files drop): "https://cloud/s/TOKEN" (also
// ".../index.php/s/TOKEN"). Its WebDAV side is "https://cloud/public.php/webdav" with the token as
// the Basic auth user and the share password, if any, as the password. false for any other URL.
// A files drop takes nothing but PUT and keeps only the last path segment (Nextcloud 31,
// FilesDropPlugin), so uploads to it get a flat name: dropName().
constexpr size_t TOKEN_MAX = 64;
bool shareLink(const char* url, char* davBase, size_t baseLen, char* token, size_t tokenLen);
// The URL as it may be shown (page, CLI, JSON): the token of an upload link and a "user:password@"
// in front of the host become "***". The whole upload link is the secret (the token is the WebDAV
// user, there often is no password), so nothing that leaves the device may carry it. Other URLs are
// copied as they are; everything behind "/s/" or "/public.php/dav/files/" is replaced, custom tokens
// included. "" stays "". Truncated if it does not fit `len`.
void maskUrl(const char* url, char* out, size_t len);
// The user of this URL is a share token too (".../public.php/webdav"): do not show it either.
bool userIsSecret(const char* url);
// What stands in for a secret user and for the token in a shown URL; never a valid URL part.
constexpr const char* MASKED = "***";

// What the /push form sends (validUrl() and the length limits are checked before).
struct ConfigForm {
	bool enabled;
	const char* url;		// empty = keep the stored target
	const char* user;		// always sent; MASKED = the token user the page was shown, unchanged
	const char* secret;		// empty = keep
	bool clearSecret;
	bool clearUrl;			// remove the target, its user and its secret
};
// The transition from the stored blob and the form to the new blob, as a pure function (host
// test). A different target or user takes the stored password with it; a token user (".../public.php/")
// never survives a change or removal of its target; an empty `user` is a change like any other.
void applyConfig(Blob& cfg, const ConfigForm& f);
// "<host>~<day>~<name>" ("<host>~~<name>" for a file directly in /BIKECOMP); the log service
// splits it again (inbox.py). false if it does not fit.
bool dropName(const char* host, const char* day, const char* name, char* out, size_t len);

struct Entry {
	char path[REL_MAX + 1];
	uint32_t size;
	uint8_t seen;			// the file is still on the card (compact() keeps only these)
};

class Manifest {
public:
	// Uses `mem` for up to `cap` entries; empties the manifest.
	void attach(Entry* mem, size_t cap);
	size_t count() const {return n;}
	size_t capacity() const {return cap;}
	const Entry& at(size_t i) const {return e[i];}

	// One line of the manifest file ("<path> <size>", trailing CR/LF allowed). Later lines win.
	// false for a malformed line (ignored) or when full.
	bool parseLine(const char* line);
	// Splits "<path> <size>" (trailing CR/LF allowed) without storing it. false if malformed.
	static bool splitLine(const char* line, char* path, size_t pathLen, uint32_t& size);
	// "<path> <size>\n"; returns the length, 0 if it does not fit.
	static size_t formatLine(const char* path, uint32_t size, char* out, size_t len);

	bool set(const char* path, uint32_t size, bool seen = false);	// insert or update; false when full
	// Not uploaded yet, or with a different size. Marks the entry as seen.
	bool needsPush(const char* path, uint32_t size);
	// Recorded with exactly this size (uploaded, or reported by the log service). Changes nothing.
	bool has(const char* path, uint32_t size) const;
	void clearSeen();									// before a walk over the card
	int find(const char* path) const;					// index or -1
	// Worth rewriting the file: it has this many lines, but only count()/seen ones are needed.
	bool needsCompaction(size_t fileLines) const;
	size_t seenCount() const;

private:
	Entry* e = nullptr;
	size_t n = 0;
	size_t cap = 0;
	size_t lowerBound(const char* path) const;
};

// Rewrite the manifest when it has at least this many lines too many.
constexpr size_t COMPACT_SLACK = 64;

// POST /push/have: the log service reports files it already has (pulled, or pushed earlier), so the
// push does not send them again. Body: lines "<path> <size>" as in the manifest, path as in
// /log/<path>. The device records a line only if the file on its card has exactly that size.
constexpr size_t HAVE_MAX_LINES = 100;
constexpr size_t HAVE_MAX_BODY = 4096;
constexpr uint32_t HOLD_MAX_S = 900;
// A path the service may report: "<day>/<name>" (validDay(), pushable() name) or a bare "<name>"
// directly in /BIKECOMP. Not CUR/, no "..", nothing deeper.
bool havePath(const char* path, uint32_t size);
// "hold" query value: decimal seconds 0..HOLD_MAX_S, nothing else. false = 400.
bool parseHold(const char* text, uint32_t& seconds);

}	// namespace PushCore
