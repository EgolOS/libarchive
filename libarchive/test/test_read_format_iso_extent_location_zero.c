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

#define __LIBARCHIVE_BUILD
#include <archive_endian.h>

/*
 * ECMA-119 reserves logical blocks 0-15 for the System Area.  A regular
 * file whose extent location is zero with a non-zero size is not valid;
 * accepting it makes the reader return reserved-area bytes as the file
 * contents.
 *
 * The test builds a minimal ISO image in memory with such a directory
 * record and checks that it is rejected.
 */

#define SECTOR 2048
#define ROOT_SECTOR 20
#define IMAGE_SECTORS 32

static void
set_both16(unsigned char *p, unsigned v)
{
	archive_le16enc(p, (uint16_t)v);
	archive_be16enc(p + 2, (uint16_t)v);
}

static void
set_both32(unsigned char *p, uint32_t v)
{
	archive_le32enc(p, v);
	archive_be32enc(p + 4, v);
}

static void
set_dir_record(unsigned char *p, uint32_t location, uint32_t size,
    unsigned char flags, const char *name, size_t name_len)
{
	p[0] = (unsigned char)(33 + name_len + (name_len % 2 == 0 ? 1 : 0));
	set_both32(p + 2, location);	/* Extent location */
	set_both32(p + 10, size);	/* Data length */
	p[18] = 126;			/* Recording date: 2026-01-01 */
	p[19] = 1;
	p[20] = 1;
	p[25] = flags;
	set_both16(p + 28, 1);		/* Volume sequence number */
	p[32] = (unsigned char)name_len;/* File identifier length */
	memcpy(p + 33, name, name_len);
}

static void
build_image(unsigned char *buff)
{
	unsigned char *pvd = buff + 16 * SECTOR;
	unsigned char *term = buff + 17 * SECTOR;
	unsigned char *root = buff + ROOT_SECTOR * SECTOR;
	unsigned char *p;

	memset(buff, 0, IMAGE_SECTORS * SECTOR);
	memcpy(buff, "SYSTEMAREA", 10);

	/* Primary Volume Descriptor */
	pvd[0] = 1;
	memcpy(pvd + 1, "CD001", 5);
	pvd[6] = 1;
	memset(pvd + 8, ' ', 32);		/* System identifier */
	memset(pvd + 40, ' ', 32);		/* Volume identifier */
	set_both32(pvd + 80, IMAGE_SECTORS);	/* Volume space size */
	set_both16(pvd + 120, 1);		/* Volume set size */
	set_both16(pvd + 124, 1);		/* Volume sequence number */
	set_both16(pvd + 128, SECTOR);		/* Logical block size */
	set_both32(pvd + 132, 10);		/* Path table size */
	archive_le32enc(pvd + 140, 18);		/* Type L path table */
	archive_be32enc(pvd + 148, 19);		/* Type M path table */
	set_dir_record(pvd + 156, ROOT_SECTOR, SECTOR, 0x02, "\0", 1);
	pvd[881] = 1;				/* File structure version */

	/* Volume Descriptor Set Terminator */
	term[0] = 255;
	memcpy(term + 1, "CD001", 5);
	term[6] = 1;

	/* Root directory: ".", "..", and a file extent at block zero. */
	p = root;
	set_dir_record(p, ROOT_SECTOR, SECTOR, 0x02, "\0", 1);
	p += p[0];
	set_dir_record(p, ROOT_SECTOR, SECTOR, 0x02, "\1", 1);
	p += p[0];
	set_dir_record(p, 0, 10, 0x00, "ZERO.BIN", 8);
}

DEFINE_TEST(test_read_format_iso_extent_location_zero)
{
	static unsigned char buff[IMAGE_SECTORS * SECTOR];
	struct archive_entry *ae;
	struct archive *a;

	build_image(buff);

	assert((a = archive_read_new()) != NULL);
	assertEqualIntA(a, ARCHIVE_OK,
	    archive_read_support_format_iso9660(a));
	assertEqualIntA(a, ARCHIVE_OK,
	    archive_read_open_memory(a, buff, sizeof(buff)));

	/* Reading the root directory rejects the invalid file record. */
	assertEqualIntA(a, ARCHIVE_FATAL, archive_read_next_header(a, &ae));
	assertEqualString("Invalid location of extent of file",
	    archive_error_string(a));

	assertEqualInt(ARCHIVE_OK, archive_read_free(a));
}
