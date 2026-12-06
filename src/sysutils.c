
//7F7D0
void init_memory(mem_t** mem, u32 capacity) {
	size_t allocation_size = sizeof(mem_t) + capacity;
	*mem = (mem_t*)calloc(1, allocation_size);
	(*mem)->capacity = capacity;
}

//7F5B0
u8* block_malloc(mem_t* mem, u32 size) {
#ifdef _arch_dreamcast
	// Keep every block 4-byte aligned. The original allocator packs blocks back to back, so
	// an odd-sized block leaves all following ones (s16/s32/pointer arrays, object command
	// tables, ...) at odd addresses. x86 doesn't care, but the SH-4 raises an address error
	// on unaligned 16/32-bit accesses - which emulators don't reproduce.
	size = (size + 3) & ~3u;
#endif
	s32 bytes_left = mem->capacity - mem->cursor;
	if (bytes_left >= (s32)size) {
		u8* data_at_cursor = mem->data + mem->cursor;
		mem->cursor += size;
		mem->len = MAX(mem->cursor, (s32)mem->len);
		return data_at_cursor;
	} else {
		printf("Memory error in block_malloc\n");
		fatal_error();
		return NULL;
	}
}

void block_free(mem_t* mem) {
	mem->cursor = 0;
	mem->len = 0;
}

#ifdef _arch_dreamcast
// Keep stdio reads from the disc off KOS's GD-ROM "stream" path.
//
// fs_iso9660 switches a file to DMA streaming whenever a read starts on a sector boundary
// into a 32-byte aligned buffer - for stdio that is the FILE buffer, which newlib mallocs
// (8-byte aligned), so it is pure chance of the heap layout whether a given file streams.
// A stream covers the whole rest of the file and has to be aborted on every seek, close or
// read of another file. On a real drive that abort can time out; KOS then resets the drive
// without restoring the read mode, and on a CD-R (Mode 2 XA) every later read fails. The
// game seeks around in its archives and stops music mid-file all the time, so it gains
// nothing from streaming anyway. Emulators and SD/ODE loaders don't show any of this.
//
// A FILE buffer that is deliberately NOT 32-byte aligned makes all reads take the classic
// path through the sector cache. fclose() doesn't free a user-supplied buffer; a buffer is
// tied to the FILE's address, which newlib only ever hands out for one open file at a time.
#define DC_FILE_BUFFER_SIZE 2048
#define DC_FILE_BUFFER_COUNT 8
static u8 dc_file_buffers[DC_FILE_BUFFER_COUNT][DC_FILE_BUFFER_SIZE + 32] __attribute__((aligned(32)));
static FILE* dc_file_buffer_owners[DC_FILE_BUFFER_COUNT];

FILE* dc_fopen_cd(const char* path) {
	FILE* fp = fopen(path, "rb");
	if (fp) {
		for (s32 i = 0; i < DC_FILE_BUFFER_COUNT; ++i) {
			if (dc_file_buffer_owners[i] == fp || dc_file_buffer_owners[i] == NULL) {
				dc_file_buffer_owners[i] = fp;
				setvbuf(fp, (char*)dc_file_buffers[i] + 8, _IOFBF, DC_FILE_BUFFER_SIZE);
				break;
			}
		}
	}
	return fp;
}
#define fopen_data(path) dc_fopen_cd(path)
#else
#define fopen_data(path) fopen(path, "rb")
#endif

FILE* open_data_file(const char* filename, bool error_is_fatal) {
	FILE* fp = fopen_data(filename);
	if (!fp) {
		char data_path[256];
		snprintf(data_path, 256, DATA_DIR PATH_SEP "%s", filename);
		fp = fopen_data(data_path);
	}
	if (!fp && error_is_fatal) {
		char message[256];
		snprintf(message, 256, "Error: couldn't locate %s\n", filename);
		fprintf(stdout, "%s", message);
		message_box(message);
        fatal_error();
	}
	return fp;
}

static mem_t* read_open_file(FILE* fp, const char* filename) {
	mem_t* result = NULL;
	if (fp) {
		// Determine the file size with fseek/ftell (fstat is not reliable across all KOS filesystems)
		int filesize = -1;
		if (fseek(fp, 0, SEEK_END) == 0) {
			long len = ftell(fp);
			if (len >= 0 && fseek(fp, 0, SEEK_SET) == 0) {
				filesize = (int)len;
			}
		}
		{
			if (filesize > 0) {
				size_t allocation_size = sizeof(mem_t) + filesize;
				result = (mem_t*) malloc(allocation_size);
				if (result) {
					((u8*)result)[allocation_size - 1] = '\0';
					result->len = filesize;
					result->capacity = filesize;
					result->cursor = 0;
					size_t bytes_read = fread(result->data, 1, filesize, fp);
					if (bytes_read != (size_t)filesize) {
						printf("Error while reading file '%s'\n", filename);
						exit(1);
					}
				}
			}
		}
		fclose(fp);
	}
	return result;
}

mem_t* read_entire_file(const char* filename, bool error_is_fatal) {
    return read_open_file(open_data_file(filename, error_is_fatal), filename);
}

s32 mem_write(void* src, mem_t* mem, size_t bytes_to_write) {
	s32 bytes_left = mem->capacity - mem->cursor;
	if (bytes_left >= 1) {
		bytes_to_write = MIN(bytes_to_write, (size_t)bytes_left);
		memcpy(mem->data + mem->cursor, src, bytes_to_write);
		mem->cursor += bytes_to_write;
		mem->len = MAX(mem->cursor, (s32)mem->len);
		return bytes_to_write;
	}
	return 0;
}

s32 mem_read(void* dest, mem_t* mem, size_t bytes_to_read) {
	s32 bytes_left = mem->len - mem->cursor;
	if (bytes_left >= 1) {
		bytes_to_read = MIN(bytes_to_read, (size_t)bytes_left);
		memcpy(dest, mem->data + mem->cursor, bytes_to_read);
		mem->cursor += bytes_to_read;
		return bytes_to_read;
	}
	return 0;
}

s32 mem_read_byte(mem_t* mem) {
	s32 byte = 0;
	s32 bytes_read = mem_read(&byte, mem, 1);
	if (bytes_read <= 0) byte = -1;
	return byte;
}

void mem_seek(mem_t* mem, s32 offset) {
	if (offset >= 0 && (u32)offset < mem->len) {
		mem->cursor = offset;
	} else {
		fatal_error();
	};
}
