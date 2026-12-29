/*-
 * Copyright (c) 2026 The libarchive contributors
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

/*
 * When a multivolume RAR5 archive switches to the next volume,
 * scan_for_signature() searches the bytes between the ENDARC block and the
 * next volume signature.  The signature must be found even when it starts
 * near the end of the search window, and when the continuation volume is
 * shorter than the search window.
 */
static void
verify_scan(const char *part1, const char *part2)
{
	const char *reffiles[] = { part1, part2, NULL };
	struct archive *a;
	struct archive_entry *ae;
	char buf[64];

	extract_reference_files(reffiles);
	assert((a = archive_read_new()) != NULL);
	assertEqualIntA(a, ARCHIVE_OK, archive_read_support_filter_all(a));
	assertEqualIntA(a, ARCHIVE_OK, archive_read_support_format_rar5(a));
	assertEqualIntA(a, ARCHIVE_OK,
	    archive_read_open_filenames(a, reffiles, 10240));
	assertEqualIntA(a, ARCHIVE_OK, archive_read_next_header(a, &ae));
	assertEqualString("helloworld.txt", archive_entry_pathname(ae));
	assertEqualInt(29, archive_entry_size(ae));
	assertEqualInt(29, archive_read_data(a, buf, sizeof(buf)));
	assertEqualMem("hello libarchive test suite!\n", buf, 29);
	assertEqualIntA(a, ARCHIVE_EOF, archive_read_next_header(a, &ae));
	assertEqualIntA(a, ARCHIVE_OK, archive_read_close(a));
	assertEqualInt(ARCHIVE_OK, archive_read_free(a));
}

DEFINE_TEST(test_read_format_rar5_multivolume_scan)
{
	/* The second volume's signature starts 508 bytes after the
	 * ENDARC block of the first volume. */
	verify_scan("test_read_format_rar5_multivolume_scan.part1.rar",
	    "test_read_format_rar5_multivolume_scan.part2.rar");

	/* The second volume is only 102 bytes long, less than the
	 * 512-byte search window. */
	verify_scan("test_read_format_rar5_multivolume_scan_short.part1.rar",
	    "test_read_format_rar5_multivolume_scan.part2.rar");
}
