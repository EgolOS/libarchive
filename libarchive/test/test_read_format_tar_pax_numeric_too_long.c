/*-
 * Copyright (c) 2026 libarchive contributors
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR(S) ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR(S) BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */
#include "test.h"

#define TAR_BLOCK_SIZE 512

static void
format_octal(char *p, size_t s, unsigned long long v)
{
	memset(p, 0, s);
	snprintf(p, s, "%0*llo", (int)s - 1, v);
}

static void
build_tar_header(char *p, const char *name, char typeflag,
    unsigned long long size)
{
	unsigned int checksum;
	size_t i;

	memset(p, 0, TAR_BLOCK_SIZE);
	snprintf(p, 100, "%s", name);
	format_octal(p + 100, 8, 0644);
	format_octal(p + 108, 8, 0);
	format_octal(p + 116, 8, 0);
	format_octal(p + 124, 12, size);
	format_octal(p + 136, 12, 0);
	memset(p + 148, ' ', 8);
	p[156] = typeflag;
	memcpy(p + 257, "ustar", 5);
	memcpy(p + 263, "00", 2);

	checksum = 0;
	for (i = 0; i < TAR_BLOCK_SIZE; ++i)
		checksum += (unsigned char)p[i];
	snprintf(p + 148, 8, "%06o", checksum);
	p[154] = '\0';
	p[155] = ' ';
}

/*
 * A numeric PAX attribute value longer than 64 bytes is rejected with
 * ARCHIVE_FATAL.  It must still leave an error message behind.
 */
DEFINE_TEST(test_read_format_tar_pax_numeric_too_long)
{
	char archive[TAR_BLOCK_SIZE * 4];
	char *pax;
	size_t len;
	struct archive_entry *ae;
	struct archive *a;

	memset(archive, 0, sizeof(archive));
	pax = archive + TAR_BLOCK_SIZE;
	/* "74 size=" + 65 bytes ("000...004") + "\n" = 74 bytes. */
	len = (size_t)snprintf(pax, TAR_BLOCK_SIZE,
	    "74 size=%064d4\n", 0);
	assertEqualInt(74, len);
	build_tar_header(archive, "./PaxHeaders/file", 'x', len);
	build_tar_header(archive + TAR_BLOCK_SIZE * 2, "file", '0', 4);

	assert((a = archive_read_new()) != NULL);
	assertEqualIntA(a, ARCHIVE_OK, archive_read_support_filter_none(a));
	assertEqualIntA(a, ARCHIVE_OK, archive_read_support_format_tar(a));
	assertEqualIntA(a, ARCHIVE_OK,
	    archive_read_open_memory(a, archive, sizeof(archive)));
	assertEqualIntA(a, ARCHIVE_FATAL, archive_read_next_header(a, &ae));
	assertEqualString("Numeric pax attribute too long",
	    archive_error_string(a));
	assertEqualInt(ARCHIVE_OK, archive_read_free(a));
}
