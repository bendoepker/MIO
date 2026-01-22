#ifndef MEDIA_IO_H
#define MEDIA_IO_H

/*
*   Media IO
*       A Single header file alternative for saving and reading media files to and from disk
*
*
*   Useful Preprocessor #defines
*
*       MEDIA_IO_IMPLEMENTATION
*           Should be defined in exactly one non-header file to compile the source
*
*       MIO_MALLOC [malloc function] / MIO_REALLOC [realloc function] / MIO_FREE [free function]
*           Defines an alternative function to malloc/realloc/free that will be
*           used as an allocator for all of the Media IO Library, this should
*           have the same prototype as the functions from the C standard library
*
*           Defining any of these means you must define the others as well
*
*       MIO_INTERNAL_BUFFER_SIZE [buffer size]
*           Defines the size of the internal buffer used in the MIOStream object in KiB,
*           default is 512 KiB
*
*       MIO_MAX_ALLOWED_FILE_NAME_LENGTH [file name length]
*           Defines the maximum file name length that will be tested for and accepted by
*           the library
*
*       MIO_ENABLE_LOGGING
*           When defined errors and warnings will be logged to stderr
*
*
*
*
*   File Overview / Table of Contents
*
*       A) External API
*           Data types
*           Function prototypes
*
*       B) Implementation
*           I) Macros / Preprocessor definitions
*           II) Data types
*           III) Internal function prototypes
*           IV) WAV Declarations
*               i) WAV Preprocessor symbols / Data types
*               ii) WAV Function prototypes
*           V) External api implementation
*           VI) Internal common api implementation
*           VII) WAV Function implementation
*
*/

#define MEDIA_IO_IMPLEMENTATION
#define MIO_ENABLE_LOGGING

typedef enum {
    WRITE,
    READ,
} MIOStreamMode;

typedef struct _MIOStream MIOStream;

/*
*   Opens a [stream] for the [file], this must be called before
*   interacting with the stream and putting data through it
*/
MIOStream* MIO_OpenStream(char* file, MIOStreamMode mode);

/*
*   Closes a [stream], this should be done after all data is written
*   to the stream
*/
void MIO_CloseStream(MIOStream *stream);

/*
*   Writes [num_samples] from [data] to the [stream]
*/
size_t MIO_WriteData(MIOStream *stream, float *data, size_t num_samples);

/*
*   Reads [num_samples] from the [stream] to [data]
*   [data] must contain enough writable space to hold at most [num_samples]
*/
size_t MIO_ReadData(MIOStream *stream, float* data, size_t num_samples);

#ifdef MEDIA_IO_IMPLEMENTATION

#ifdef _WIN32
# define _CRT_SECURE_NO_WARNINGS
#endif

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#if !defined(MIO_MALLOC) && !defined(MIO_FREE) && !defined(MIO_REALLOC)
# include <stdlib.h>
# define MIO_MALLOC malloc
# define MIO_FREE free
# define MIO_REALLOC realloc
#else
# if !defined(MIO_FREE) || !defined(MIO_MALLOC) || !defined(MIO_REALLOC)
#  error "Error: MIO_FREE, MIO_MALLOC, MIO_REALLOC must all be either defined or undefined together"
# endif
#endif

#ifdef MIO_ENABLE_LOGGING
# include <stdarg.h>
# define MIO_ERROR(fmt, ...) \
    _mio_log("[ERROR] " fmt, ##__VA_ARGS__)
# define MIO_WARNING(fmt, ...) \
    _mio_log("[WARNING] " fmt, ##__VA_ARGS__)
# define MIO_INFO(fmt, ...) \
    _mio_log("[INFO] " fmt, ##__VA_ARGS__)

[[gnu::format(printf, 1, 2)]]
static void _mio_log(const char* s, ...) {
    va_list ap;
    va_start(ap, s);
    vfprintf(stderr, s, ap);
    va_end(ap);
    fprintf(stderr, "\n");
    fflush(stderr);
}
#else
# define MIO_ERROR(fmt, ...)
# define MIO_WARNING(fmt, ...)
#endif //MIO_ENABLE_LOGGING


#define KiB(x) ((unsigned long long)(x) * 1024)
#define MiB(x) (KiB(x) * 1024)
#define GiB(x) (MiB(x) * 1024)

#if !defined(MIO_INTERNAL_BUFFER_SIZE)
# define MIO_INTERNAL_BUFFER_SIZE 512
#endif

#define _MIO_INTERNAL_BUFFER_SIZE KiB(MIO_INTERNAL_BUFFER_SIZE)

#if !defined(MIO_MAX_ALLOWED_FILE_NAME_LENGTH)
# define MIO_MAX_ALLOWED_FILE_NAME_LENGTH 255
#endif

#define MIO_ZERO_MEM(ptr) \
    memset(ptr, 0, sizeof(*ptr))

#define MIO_MAX(x, y) \
    ((x > y) ? x : y)
#define MIO_MIN(x, y) \
    ((x > y) ? y : x)

// Internal Data Types

typedef enum {
    UNKNOWN,
    WAV,
} _MIOFileType;

typedef enum {
    FLOAT_32,
    FLOAT_64,
    UNSIGNED_INT_8,
    INT_16,
    INT_24,
    INT_32,
    INT_64,
} _MIOSampleFormat;

typedef struct _MIOWavListInfo_ _MIOWavListInfo;

struct _MIOWavListInfo_ {
    uint32_t sz;
    char tag[4];
    char* txt;
    _MIOWavListInfo *next;
};

typedef struct {
    // NOTE: Throughout this struct the 'offset' field denotes the location that the
    //       data portion of the chunk begins, not the location of the chunk tag or
    //       the length field.
    //       The 'sz' field always denotes the size of the chunk
    uint32_t sz;
    struct {
        uint32_t sz;
        size_t offset;
        uint16_t af;                // Audio Format
        uint16_t nch;               // Number of Channels
        uint32_t sr;                // Sample Rate
        uint32_t br;                // Byte Rate
        uint16_t bb;                // Bytes per Block
        uint16_t bs;                // Bits per Sample
        uint16_t esz;               // Bytes in the chunk extension
        uint16_t vbs;               // Valid bits per sample
        uint32_t cm;                // Channel Mask
        uint8_t sfg[16];            // Sub-format GUID
    } fmt;
    struct {
        uint32_t sz;
        size_t offset;
    } junk;                         // WARN: This implies that there will only be one JUNK chunk but that is not necessarily true
    struct {
        size_t sz;
        size_t offset;
        size_t dc;                  // Data cursor AKA current offset from wav.data.offset
        size_t bps;                 // Number of bytes in each sample
    } data;
    struct {
        uint32_t sz;
        uint32_t ns;                // Number of samples contained in the file
        size_t offset;
    } fact;
    struct {
    } smpl;
    struct {
        uint32_t sz;
        _MIOWavListInfo* info;
    } list;
} _MIOWavData;

struct _MIOStream {
    _MIOFileType file_type;
    MIOStreamMode mode;             // Read, Write, etc
    _MIOSampleFormat sample_format;

    uint8_t eof;                    // End of file bit
    FILE* file;
    size_t file_length;             // Size of the actual file
    size_t data_length;             // Amount of data within the buffer
    size_t buffer_capacity;         // Amount of data that the buffer can store
    void* buffer;                   // Buffered data
    void* tmp_buf;                  // Temporary buffer

    size_t buffer_cursor;           // Position in the buffer that will be read or written to next
    union {
        _MIOWavData wav;
    };
};

// Internal Function Declarations

/*
*   Find the length of [str] up to a max length of [n]
*/
static size_t _strnlen(const char* str, size_t n);

/*
*   Reads [file_name] to figure out what the file type is based on the file extension
*/
static _MIOFileType _FileTypeFromExtension(const char* file_name, uint32_t length);

/*
*   Returns 0 if [expected_type] matches the contents of [s], else returns
*   a non-zero return value
*/
static int _VerifyFileType(MIOStream* s, const _MIOFileType expected_type);

/*
*   Reads the content of the stream to get the actual file type that it contains,
*   disregards any clues from the file extension
*/
static _MIOFileType _GetActualFileType(MIOStream* s);

/*
*   Returns a string representation of the _MIOFileType [ft]
*/
static char* _FileTypeToString(_MIOFileType ft);

/*
*   Updates the internal buffer to contain the next block of data
*/
static void _ReadBlockIntoStream(MIOStream* s);

/*
*   Reads the metadata of a file, if applicable
*/
static void _ReadFileMetadata(MIOStream* s);

/*
*   Writes [n] bytes to [s] from [buf]
*/
//TODO:
static int _MIOWriteBytes(MIOStream *s, void* buf, size_t n);

/*
*   Reads [n] bytes from [s] to [buf]
*
*   Returns the number of bytes read, if the returned value is less than [n]
*   then it has reached the end of the stream
*/
static int _MIOReadBytes(MIOStream *s, void* buf, size_t n);

/*
*   Get the current offset in the file
*/
static size_t _MIOGetFileOffset(MIOStream *s);

/*
*   _MIOReadBytes[n]() reads bytes from [s] to [buf] but returns 1 on failure and
*   0 on success
*/
static inline int _MIOReadBytes64(MIOStream *s, void *buf);
static inline int _MIOReadBytes32(MIOStream *s, void *buf);
static inline int _MIOReadBytes16(MIOStream *s, void *buf);
static inline int _MIOReadBytes8(MIOStream *s, void *buf);
static inline int _MIOReadBytes4(MIOStream *s, void *buf);
static inline int _MIOReadBytes2(MIOStream *s, void *buf);
static inline int _MIOReadBytes1(MIOStream *s, void *buf);

/*
*   Reads [n] bytes from [s] into [buf] but does not update the cursor location
*
*   Returns the number of bytes read, if the value is less than [n] it has reached
*   the end of the stream
*/
static int _MIOPeekBytes(MIOStream *s, void* buf, size_t n);

/*
*   Sets the buffer cursor to [n]
*
*   Returns 0 on success, returns 1 on out of bounds error
*/
static int _MIOSeekToOffset(MIOStream *s, size_t n);

/*
*-------------------------------------------------------------------------------
*                           Sample type converters
*-------------------------------------------------------------------------------
*/
size_t _BytesPerSampleType(_MIOSampleFormat af);
void _ConvertToFloat(void* input_buffer, float* output_buffer,
                           _MIOSampleFormat input_type, size_t buffer_size);
void _ConvertFromFloat(float* input_buffer, void* output_buffer,
                            _MIOSampleFormat output_type, size_t buffer_size);
static inline void _int16_to_float32(int16_t* input_buffer, float* output_buffer, uint32_t buffer_size);
static inline void _int24_to_float32(void* input_buffer, float* output_buffer, uint32_t buffer_size);
static inline void _int32_to_float32(int32_t* input_buffer, float* output_buffer, uint32_t buffer_size);
static inline void _float32_to_int16(float* input_buffer, int16_t* output_buffer, uint32_t buffer_size);
static inline void _float32_to_int24(float* input_buffer, void* output_buffer, uint32_t buffer_size);
static inline void _float32_to_int32(float* input_buffer, int32_t* output_buffer, uint32_t buffer_size);

/*
*-------------------------------------------------------------------------------
*                                WAV Definitions
*-------------------------------------------------------------------------------
*/
#define WAVE_FORMAT_PCM 0x0001
#define WAVE_FORMAT_IEEE_FLOAT 0x0003
#define WAVE_FORMAT_EXTENSIBLE 0xFFFE

const char list_tags[][4] = {
    "IARL", "IART", "ICMS", "ICMT", "ICOP", "ICRD",
    "IENG", "IGNR", "IKEY", "IMED", "INAM", "IPRD",
    "ISBJ", "ISFT", "ISRC", "ISRF", "ITCH", {0}
};

/*
*-------------------------------------------------------------------------------
*                             WAV Function Prototypes
*-------------------------------------------------------------------------------
*/

static size_t _WAV_ReadData(MIOStream *s, float* data, size_t num_samples);
static size_t _WAV_WriteData(MIOStream *s, float* data, size_t num_samples); //TODO:

/*
*   Returns 1 if [tag1] and [tag2] are the same, else it returns 0
*/
static int _WAV_TagCmp(const char* tag1, const char* tag2);

/*
*   WAV Chunk Readers, returns 1 on failure and 0 on success
*/
static int _WAV_ReadFMTChunk(MIOStream *s);
static int _WAV_ReadChunkUnknown(MIOStream *s);
static int _WAV_ReadFACTChunk(MIOStream *s);
static int _WAV_ReadJUNKChunk(MIOStream *s);
static int _WAV_ReadDATAChunk(MIOStream *s);
static int _WAV_ReadLISTChunk(MIOStream *s);
static int _WAV_CheckLISTINFOTag(const char* tag);
static int _WAV_ReadLISTINFOChunk(MIOStream *s, const char* tag);   // This function returns the number of bytes read, failure is denoted by a 0 or -1

/*
*   Creates a _MIOWavListInfo node in the 
*/
static _MIOWavListInfo* _WAV_AppendListInfoNode(MIOStream *s);

/*
*   Reads and parses the header chunks of [s]
*
*   Returns a non zero code if an error occurs
*/
static int _WAV_ReadHeaderChunks(MIOStream *s);

/*
*-------------------------------------------------------------------------------
*                          External function definitions
*-------------------------------------------------------------------------------
*/

MIOStream* MIO_OpenStream(char *file, MIOStreamMode mode) {
    MIOStream* stream = 0;

    if(!file || strcmp(file, "") == 0)
        goto error;

    stream = MIO_MALLOC(sizeof(*stream));
    if(!stream)
        goto error;

    MIO_ZERO_MEM(stream);

    stream->buffer = MIO_MALLOC(_MIO_INTERNAL_BUFFER_SIZE);
    if(!stream->buffer)
        goto error;
    stream->buffer_capacity = (_MIO_INTERNAL_BUFFER_SIZE);

    stream->tmp_buf = MIO_MALLOC(_MIO_INTERNAL_BUFFER_SIZE);
    if(!stream->tmp_buf)
        goto error;

    size_t file_name_length = _strnlen(file, MIO_MAX_ALLOWED_FILE_NAME_LENGTH);
    _MIOFileType guessed_file_type = _FileTypeFromExtension(file, file_name_length);

    switch(stream->mode = mode)
    {
    case READ:
        {
            stream->file = fopen(file, "rb");
            if(!stream->file)
                goto error;

            fseek(stream->file, 0, SEEK_END);
            stream->file_length = ftell(stream->file);
            fseek(stream->file, 0, SEEK_SET);

            _ReadBlockIntoStream(stream);

            uint8_t extension_mismatch = _VerifyFileType(stream, guessed_file_type);
            if(extension_mismatch) {
                MIO_WARNING("File [%s] does not match it's file extension", file);
                stream->file_type = _GetActualFileType(stream);
                if(stream->file_type == UNKNOWN)
                    goto error;
                MIO_INFO("%s file type detected in file [%s]", _FileTypeToString(stream->file_type), file);
            } else {
                stream->file_type = guessed_file_type;
            }

            _ReadFileMetadata(stream);

            break;
        }
    case WRITE:
        {
            //TODO:
            if(guessed_file_type == UNKNOWN) {
                goto error;
            }
            stream->file_type = guessed_file_type;
            break;
        }
    default:
        goto error;
    }


    return stream;

error:
    if(stream->tmp_buf)
        MIO_FREE(stream->tmp_buf);
    if(stream->buffer)
        MIO_FREE(stream->buffer);
    if(stream->file)
        fclose(stream->file);
    if(stream) MIO_FREE(stream);
    return 0;
}

void MIO_CloseStream(MIOStream *s) {
    if(s->buffer)
        MIO_FREE(s->buffer);
    if(s->file)
        fclose(s->file);
    MIO_FREE(s);
}

size_t MIO_ReadData(MIOStream *s, float* data, size_t num_samples) {
    switch(s->file_type) {
        case WAV:
            return _WAV_ReadData(s, data, num_samples);
        case UNKNOWN:
            return 0;
    }
}

/*
*-------------------------------------------------------------------------------
*                          Internal function definitions
*-------------------------------------------------------------------------------
*/

static size_t _strnlen(const char* str, size_t n) {
    const char *str2 = str;
    while(n-- > 0 && *str2) {
        str2++;
    }
    return str2 - str;
}

static _MIOFileType _FileTypeFromExtension(const char* file_name, uint32_t length) {
    unsigned int extension_pos = 0;
    char extension_container[128] = {0};

    for(int i = length - 1; i >= 0; i--) {
        if(file_name[i] == '.') {
            extension_pos = i + 1;
        }
    }

    unsigned int extension_length = length - extension_pos;

    if(extension_pos == 0 ||
        extension_pos == length - 1 ||
        extension_length < 1 ||
        extension_length > 128)
        return UNKNOWN;

    strncpy(extension_container, file_name + extension_pos, extension_length);

    switch(extension_length) {
        case 3:
        {
            if(strncmp("wav", extension_container, 3) == 0) {
                return WAV;
            } else {
                return UNKNOWN;
            }
        }
        default:
            return UNKNOWN;
    }

    return UNKNOWN;
}

static int _VerifyFileType(MIOStream* s, const _MIOFileType expected_type) {
    /* Test that the expected file type and the file contents match,
     * if they do not match return a non-zero value */
    switch(expected_type) {
        case WAV:
        {
            const char header_tag[4] = "RIFF";
            const char format_tag[4] = "WAVE";
            char container[12] = {0};
            if(_MIOPeekBytes(s, container, 12) != 12) {
                return 1;
            }

            if(strncmp(container, header_tag, 4) != 0 || strncmp(container + 8, format_tag, 4) != 0)
                return 1;

            return 0;
        }
        default:
            return 1;
    }
}

static _MIOFileType _GetActualFileType(MIOStream* s) {
    if(s->file_length >= 12)
    {
        /* Guess Wav File */
        const char header_tag[4] = "RIFF";
        const char format_tag[4] = "WAVE";
        char container[12] = {0};
        if(_MIOPeekBytes(s, container, 12) != 12)
            return UNKNOWN;

        if((strncmp(container, header_tag, 4) == 0) &&
           (strncmp(container + 8, format_tag, 4) == 0))
            return WAV;
    }

    return UNKNOWN;
}

static void _ReadFileMetadata(MIOStream* s) {
    switch(s->file_type) {
        case WAV:
        {
            _WAV_ReadHeaderChunks(s);
            break;
        }
        default:
            return;
    }
}

static char* _FileTypeToString(_MIOFileType ft) {
    switch(ft) {
        case WAV: return "WAV";
        case UNKNOWN: return "UNKNOWN";
    }
}

static void _ReadBlockIntoStream(MIOStream* s) {
    if(s->eof) return;

    s->buffer_cursor = 0;
    s->data_length = fread(s->buffer, 1, s->buffer_capacity, s->file);
    if(feof(s->file))
        s->eof = 1;
}

static int _MIOReadBytes(MIOStream *s, void* buf, size_t n) {
    if(!s)
        return -1;

    if(s->mode != READ)
        return -1;


    size_t bytes_in_stream = s->data_length - s->buffer_cursor;
    if(bytes_in_stream > n) {
        memcpy(buf, (void*)((char*)s->buffer + s->buffer_cursor), n);
        s->buffer_cursor += n;
        return n;
    } else if(bytes_in_stream == n) {
        memcpy(buf, (void*)((char*)s->buffer + s->buffer_cursor), n);

        /* If eof gets reached by PeekBytes before this call then the buffer
        *  cursor won't be updated and garbage data can be read, this prevents that */
        s->buffer_cursor = 0;
        s->data_length = 0;

        _ReadBlockIntoStream(s);
        return n;
    } else {
        size_t num_read = 0;

        // Read initial partial buffer
        if(s->buffer_cursor && (s->data_length == s->buffer_capacity)) {
            memcpy(buf, (void*)((char*)s->buffer + s->buffer_cursor), bytes_in_stream);
            num_read += bytes_in_stream;
            s->buffer_cursor += num_read;
            _ReadBlockIntoStream(s);
        }

        // Read full buffers
        while(
            ((n -= num_read) >= s->buffer_capacity) &&
            (s->data_length == s->buffer_capacity) &&
            (!s->eof)
        ) {
            memcpy((void*)((char*)buf + num_read), s->buffer, s->data_length);
            num_read += s->data_length;
            _ReadBlockIntoStream(s);
        }

        // Read final partial buffer
        bytes_in_stream = s->data_length - s->buffer_cursor;
        if(n >= bytes_in_stream) {
            memcpy((void*)((char*)buf + num_read), (void*)((char*)s->buffer + s->buffer_cursor), bytes_in_stream);
            num_read += bytes_in_stream;
            s->buffer_cursor += bytes_in_stream;
            _ReadBlockIntoStream(s);
        } else if (n < bytes_in_stream) {
            memcpy((void*)((char*)buf + num_read), (void*)((char*)s->buffer + s->buffer_cursor), n);
            s->buffer_cursor += n;
            num_read += n;
        }

        return num_read;
    }
}

static inline int _MIOReadBytes64(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 64) != 64)
        return 1;
    return 0;
}

static inline int _MIOReadBytes32(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 32) != 32)
        return 1;
    return 0;
}

static inline int _MIOReadBytes16(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 16) != 16)
        return 1;
    return 0;
}

static inline int _MIOReadBytes8(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 8) != 8)
        return 1;
    return 0;
}

static inline int _MIOReadBytes4(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 4) != 4)
        return 1;
    return 0;
}

static inline int _MIOReadBytes2(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 2) != 2)
        return 1;
    return 0;
}

static inline int _MIOReadBytes1(MIOStream *s, void *buf) {
    if(_MIOReadBytes(s, buf, 1) != 1)
        return 1;
    return 0;
}

static int _MIOPeekBytes(MIOStream *s, void* buf, size_t n) {
    if(!s)
        return -1;

    if(s->mode != READ)
        return -1;

    size_t bytes_in_stream = s->data_length - s->buffer_cursor;
    if(n <= bytes_in_stream) {
        memcpy(buf, (void*)((char*)s->buffer + s->buffer_cursor), n);
        return n;
    } else {
        size_t file_location = ftell(s->file);
        if(n > (s->file_length - file_location)) {
            memcpy(buf, (void*)((char*)s->buffer + s->buffer_cursor), bytes_in_stream);
            size_t num_read = fread((void*)((char*)buf + bytes_in_stream), 1, s->file_length - file_location, s->file);
            fseek(s->file, file_location, SEEK_SET);
            return num_read + bytes_in_stream;
        } else {
            memcpy(buf, (void*)((char*)s->buffer + s->buffer_cursor), bytes_in_stream);
            size_t num_left = n - bytes_in_stream;
            num_left = fread((void*)((char*)buf + bytes_in_stream), 1, num_left, s->file);
            fseek(s->file, file_location, SEEK_SET);
            return num_left + bytes_in_stream;
        }
    }
}

static int _MIOSkipBytes(MIOStream *s, size_t n) {
    if(!s)
        return -1;

    if(s->mode != READ)
        return -1;

    if((s->data_length - s->buffer_cursor) > n) {
        s->buffer_cursor += n;
        return n;
    } else {
        size_t head_length = s->data_length - s->buffer_cursor; // Length left in buffer
        size_t file_length = s->file_length - ftell(s->file);   // Length in file after file cursor
        size_t total_length = file_length + head_length;        // Length left in file and buffer
        size_t skip = 0;
        if(n >= total_length) {
            fseek(s->file, 0, SEEK_END);
            s->eof = 1;
            s->buffer_cursor = s->data_length; // Safety for _MIOGetFileOffset
            return total_length;
        }

        n -= head_length;
        skip = n / s->buffer_capacity;
        n -= skip * s->buffer_capacity;
        fseek(s->file, skip * s->buffer_capacity, SEEK_CUR);
        _ReadBlockIntoStream(s);
        s->buffer_cursor += n;
        return (n + (skip * s->buffer_capacity) + head_length);
    }
}

static int _MIOSeekToOffset(MIOStream *s, size_t n) {
    if(!s)
        return 1;

    MIO_INFO("HERE");
    if(s->mode == READ) {
        if(s->file_length < n)
            return 1;

        size_t file_pos = ftell(s->file);
        size_t buffer_pos = file_pos - s->data_length;
        if(n > buffer_pos && n < buffer_pos + s->data_length) {
            s->buffer_cursor = n - buffer_pos;
            return 0;
        } else {
            if(s->eof) s->eof = 0;
            fseek(s->file, n, SEEK_SET);
            _ReadBlockIntoStream(s);
            return 0;
        }
        return 0;
    } else {
        return 1;
    }
}

static size_t _MIOGetFileOffset(MIOStream *s) {
    return (ftell(s->file) - s->data_length + s->buffer_cursor);
}

/*
*-------------------------------------------------------------------------------
*                           Sample type converters
*-------------------------------------------------------------------------------
*/

static size_t _BytesPerSampleType(_MIOSampleFormat af) {
    switch(af) {
        case FLOAT_32: return 4;
        case FLOAT_64: return 8;
        case UNSIGNED_INT_8: return 1;
        case INT_16: return 2;
        case INT_24: return 3;
        case INT_32: return 4;
        case INT_64: return 8;
    }
}

static void _ConvertToFloat(void* input_buffer, float* output_buffer,
                           _MIOSampleFormat input_type, size_t buffer_size) {
    switch(input_type) {
        case INT_16:
            _int16_to_float32(input_buffer, output_buffer, buffer_size);
            return;
        case INT_24:
            _int24_to_float32(input_buffer, output_buffer, buffer_size);
            return;
        case INT_32:
            _int32_to_float32(input_buffer, output_buffer, buffer_size);
            return;
        case FLOAT_32:
            memcpy(output_buffer, input_buffer, buffer_size * sizeof(float));
            return;
        default:
            MIO_ERROR("Sample format [%d] converter needs implemented", input_type);
            return;
    }
}
static void _ConvertFromFloat(float* input_buffer, void* output_buffer,
                            _MIOSampleFormat output_type, size_t buffer_size) {
    switch(output_type) {
        case INT_16:
            _float32_to_int16(input_buffer, output_buffer, buffer_size);
            return;
        case INT_24:
            _float32_to_int24(input_buffer, output_buffer, buffer_size);
            return;
        case INT_32:
            _float32_to_int32(input_buffer, output_buffer, buffer_size);
            return;
        case FLOAT_32:
            memcpy(output_buffer, input_buffer, buffer_size * sizeof(float));
            return;
        default:
            MIO_ERROR("Sample format [%d] converter needs implemented", output_type);
            return;
    }
}
static inline void _int16_to_float32(int16_t* in, float* out, uint32_t size) {
    for(uint32_t i = 0; i < size; i++) {
        out[i] = in[i] / 32768.0f;
    }
}

static inline void _int24_to_float32(void* in, float* out, uint32_t size) {
    uint8_t* ib = (uint8_t*)in;
    //NOTE: The only supported architecture is little endian
    for(uint32_t i = 0; i < size; i++) {

        int32_t tmp = (ib[i*3 + 0]) |
                      (ib[i*3 + 1] << 8) |
                      (ib[i*3 + 2] << 16);

        if(tmp & 0x800000)
            tmp |= 0xFF000000;

        out[i] = tmp / 8388608.0f;
    }
}

static inline void _int32_to_float32(int32_t* in, float* out, uint32_t size) {
    for(uint32_t i = 0; i < size; i++) {
        out[i] = in[i] / 2147483648.0f;
    }
}


static inline void _float32_to_int16(float* in, int16_t* out, uint32_t size) {
    for(uint32_t i = 0; i < size; i++) {
        out[i] = in[i] * 32767.f; //Slight loss of precision for negative samples
    }
}

static inline void _float32_to_int24(float* in, void* out, uint32_t size) {
    uint8_t* ob = (uint8_t*)out;
    int32_t tmp;
    for(uint32_t i = 0; i < size; i++) {
        tmp = in[i] * 8388607.f;
        // NOTE: Little endian byte order assumed
        ob[(i * 3) + 0] = tmp & 0xFF;
        ob[(i * 3) + 1] = (tmp >> 8) & 0xFF;
        ob[(i * 3) + 2] = (tmp >> 16) & 0xFF;
    }
}

static inline void _float32_to_int32(float* in, int32_t* out, uint32_t size) {
    for(uint32_t i = 0; i < size; i++) {
        out[i] = in[i] * 2147483647.f;
    }
}

/*
*-------------------------------------------------------------------------------
*                             WAV Function Definitions
*-------------------------------------------------------------------------------
*/

static size_t _WAV_ReadData(MIOStream *s, float* data, size_t num_samples) {
    size_t num_left = (s->wav.data.sz - s->wav.data.dc) / s->wav.data.bps;
    if(!num_left)
        return 0;
    size_t num_to_read = MIO_MIN(num_samples, num_left);
    size_t num_read = _MIOReadBytes(s, s->tmp_buf, num_to_read * s->wav.data.bps);
    _ConvertToFloat(s->tmp_buf, data, s->sample_format, num_read / s->wav.data.bps);
    s->wav.data.dc += num_read * s->wav.data.bps;
    return num_read / s->wav.data.bps;
}

static int _WAV_TagCmp(const char* tag1, const char* tag2) {
    return ((tag1[0] == tag2[0]) && (tag1[1] == tag2[1])) &&
            ((tag1[2] == tag2[2]) && (tag1[3] == tag2[3]));
}

static int _WAV_ReadFMTChunk(MIOStream *s) {
    if(_MIOReadBytes4(s, &s->wav.fmt.sz))
        return 1;

    switch(s->wav.fmt.sz) {
        case 16:
        {
            if(_MIOReadBytes2(s, &s->wav.fmt.af) ||
               _MIOReadBytes2(s, &s->wav.fmt.nch) ||
               _MIOReadBytes4(s, &s->wav.fmt.sr) ||
               _MIOReadBytes4(s, &s->wav.fmt.br) ||
               _MIOReadBytes2(s, &s->wav.fmt.bb) ||
               _MIOReadBytes2(s, &s->wav.fmt.bs))
                return 1;

            if(s->wav.fmt.af == WAVE_FORMAT_PCM) {
                /* The format is uncompressed integers based on the size */
                if(s->wav.fmt.bs % 8 != 0) {
                    MIO_ERROR("Bit depths that are not a multiple of 8 are not supported");
                    return 1;
                }

                if(s->wav.fmt.bs == 8) {
                    s->sample_format = UNSIGNED_INT_8;
                } else if (s->wav.fmt.bs == 16) {
                    s->sample_format = INT_16;
                } else if (s->wav.fmt.bs == 24) {
                    s->sample_format = INT_24;
                } else if (s->wav.fmt.bs == 32) {
                    s->sample_format = INT_32;
                } else {
                    MIO_ERROR("Bit depth of [%d] is not supported", s->wav.fmt.bs);
                    return 1;
                }
            } else if(s->wav.fmt.af == WAVE_FORMAT_IEEE_FLOAT) {
                s->sample_format = FLOAT_32;
            } else {
                MIO_ERROR("WAV Audio encoding [%d] is not supported", s->wav.fmt.af);
            }
            break;
        }
        case 18:
        {
            if(_MIOReadBytes2(s, &s->wav.fmt.af) ||
               _MIOReadBytes2(s, &s->wav.fmt.nch) ||
               _MIOReadBytes4(s, &s->wav.fmt.sr) ||
               _MIOReadBytes4(s, &s->wav.fmt.br) ||
               _MIOReadBytes2(s, &s->wav.fmt.bb) ||
               _MIOReadBytes2(s, &s->wav.fmt.bs) ||
               _MIOReadBytes2(s, &s->wav.fmt.esz))
                return 1;

            if(s->wav.fmt.esz != 0)
                return 1;

            if(s->wav.fmt.af == WAVE_FORMAT_PCM) {
                /* The format is uncompressed integers based on the size */
                if(s->wav.fmt.bs % 8 != 0) {
                    MIO_ERROR("Bit depths that are not a multiple of 8 are not supported");
                    return 1;
                }

                if(s->wav.fmt.bs == 8) {
                    s->sample_format = UNSIGNED_INT_8;
                } else if (s->wav.fmt.bs == 16) {
                    s->sample_format = INT_16;
                } else if (s->wav.fmt.bs == 24) {
                    s->sample_format = INT_24;
                } else if (s->wav.fmt.bs == 32) {
                    s->sample_format = INT_32;
                } else {
                    MIO_ERROR("Bit depth of [%d] is not supported", s->wav.fmt.bs);
                    return 1;
                }
            } else if(s->wav.fmt.af == WAVE_FORMAT_IEEE_FLOAT) {
                s->sample_format = FLOAT_32;
            } else {
                MIO_ERROR("WAV Audio encoding [%d] is not supported", s->wav.fmt.af);
            }
            break;
        }
        case 40:
        {
            if(_MIOReadBytes2(s, &s->wav.fmt.af) ||
               _MIOReadBytes2(s, &s->wav.fmt.nch) ||
               _MIOReadBytes4(s, &s->wav.fmt.sr) ||
               _MIOReadBytes4(s, &s->wav.fmt.br) ||
               _MIOReadBytes2(s, &s->wav.fmt.bb) ||
               _MIOReadBytes2(s, &s->wav.fmt.bs) ||
               _MIOReadBytes2(s, &s->wav.fmt.esz))
                return 1;
            if(s->wav.fmt.esz != 22)
                return 1;
            if(_MIOReadBytes2(s, &s->wav.fmt.vbs) ||
               _MIOReadBytes4(s, &s->wav.fmt.cm) ||
               _MIOReadBytes16(s, &s->wav.fmt.sfg))
                return 1;
            MIO_ERROR("TODO: 40 Byte fmt chunk needs implemented");
            return 1;
            break;
        }
        default:
            return 1;
    }

    s->wav.data.bps = _BytesPerSampleType(s->sample_format);

    return 0;
}

static int _WAV_ReadChunkUnknown(MIOStream *s) {
    uint32_t length = 0;
    if(_MIOReadBytes4(s, &length))
        return 1;

    _MIOSkipBytes(s, length);
    return 0;
}

static int _WAV_ReadFACTChunk(MIOStream *s) {
    if(_MIOReadBytes4(s, &s->wav.fact.sz))
        return 1;

    s->wav.fact.offset = _MIOGetFileOffset(s);

    if(_MIOReadBytes4(s, &s->wav.fact.ns))
        return 1;

    if(s->wav.fact.sz > 4)
        _MIOSkipBytes(s, s->wav.fact.sz - 4);

    return 0;
}

static int _WAV_ReadJUNKChunk(MIOStream *s) {
    if(_MIOReadBytes4(s, &s->wav.junk.sz))
        return 1;

    s->wav.junk.offset = _MIOGetFileOffset(s);

    if(_MIOSkipBytes(s, s->wav.junk.sz) != s->wav.junk.sz)
        return 1;
    return 0;
}

static int _WAV_ReadDATAChunk(MIOStream *s) {
    if(_MIOReadBytes4(s, &s->wav.data.sz))
        return 1;

    s->wav.data.offset = _MIOGetFileOffset(s);

    if(_MIOSkipBytes(s, s->wav.data.sz) != s->wav.data.sz)
        return 1;
    return 0;
}

static _MIOWavListInfo* _WAV_AppendListInfoNode(MIOStream *s) {
    _MIOWavListInfo *node = s->wav.list.info;
    while(node != 0)
        node = node->next;
    node = MIO_MALLOC(sizeof *node);
    if(!node) return 0;
    MIO_ZERO_MEM(node);
    return node;
}

static int _WAV_CheckLISTINFOTag(const char* tag) {
    for(int i = 0; *list_tags[i]; i++) {
        if(_WAV_TagCmp(tag, list_tags[i]))
           return 0;
    }
    return 1;
}

static int _WAV_ReadLISTINFOChunk(MIOStream *s, const char* tag) {
    // If the tag type isn't supported we'll just skip it
    if(_WAV_CheckLISTINFOTag(tag)) {
        uint32_t length = 0;
        if(_MIOReadBytes4(s, &length))
            return -1;
        return 4 + _MIOSkipBytes(s, length);
    }

    size_t num_read = 4; // Start at 4 because we read the chunk size
    _MIOWavListInfo* node = _WAV_AppendListInfoNode(s);
    if(!node) return -1;
    if(_MIOReadBytes4(s, &node->sz))
        return -1;

    if(node->sz & 1)
        node->sz++;

    node->txt = MIO_MALLOC(node->sz);
    if(!node->txt)
        return -1;
    MIO_ZERO_MEM(node->txt);

    memcpy(node->tag, tag, 4);

    num_read += _MIOReadBytes(s, node->txt, node->sz);
    if(num_read - 4 != node->sz)
        return -1;

    MIO_INFO("LIST INFO Chunk [%.4s] with length %u and text: %.*s", tag, node->sz, node->sz, node->txt);

    return num_read;
}


static int _WAV_ReadLISTChunk(MIOStream *s) {
    if(_MIOReadBytes4(s, &s->wav.list.sz))
        return 1;

    if(s->wav.list.sz < 4) {
        _MIOSkipBytes(s, s->wav.list.sz);
        return 0;
    } else {
        size_t bytes_read = 4; // Start at 4 because of the LIST chunk identifier
        char list_tag[4] = {0};
        if(_MIOReadBytes4(s, list_tag))
            return 1;

        if(_WAV_TagCmp(list_tag, "INFO")) {
            /* The INFO chunk does not have its own size field but
             * rather inherits the field from its parent chunk
             * thus a block looks like
             * [LIST####INFOtag1####tagtext_tag2####tagtext_]
             * Each tag within the text contains the length of the tag
             * then the text associated with the tag, if the length is
             * not word aligned (i.e. tag_length & 1 is not 0) then a
             * padding byte is added to the end of the text, it is not
             * guaranteed that text will be null terminated, but any
             * files sourced using ffmpeg will be */
            do {
                if(_MIOReadBytes4(s, list_tag))
                    return 1;
                bytes_read += 4;
                int num_read = _WAV_ReadLISTINFOChunk(s, list_tag);
                if(num_read <= 0)
                    return 1;
                else bytes_read += num_read;
            } while(s->wav.list.sz - bytes_read > 8);
            size_t remainder = s->wav.list.sz - bytes_read;
            if(remainder > 0)
                _MIOSkipBytes(s, remainder);
        } else {
            _MIOSkipBytes(s, s->wav.list.sz - bytes_read);
        }
    }

    return 0;
}

static int _WAV_ReadHeaderChunks(MIOStream *s) {
    char cur_tag[4] = {0};
    if(_MIOReadBytes4(s, cur_tag))
        return 1;

    if(!_WAV_TagCmp(cur_tag, "RIFF")) {
        MIO_ERROR("Malformed WAV header where RIFF tag should be");
        return 1;
    }

    if(_MIOReadBytes4(s, &s->wav.sz))
        return 1;
    if((s->wav.sz + 8) != s->file_length) {
        MIO_ERROR("File length does not match main chunk size");
        return 1;
    }

    if(_MIOReadBytes4(s, cur_tag))
        return 1;
    if(!_WAV_TagCmp(cur_tag, "WAVE")) {
        MIO_ERROR("Malformed WAV header where WAVE tag should be");
        return 1;
    }

    uint8_t fmt = 0, data = 0;
    if(_MIOReadBytes4(s, cur_tag))
        return 1;
    for(;;) {
        if(s->eof && (s->data_length == s->buffer_cursor))
            break;

        if(_WAV_TagCmp(cur_tag, "JUNK")) {
            if(_WAV_ReadJUNKChunk(s))
                return 1;
        } else if(!fmt && _WAV_TagCmp(cur_tag, "fmt ")) {
            if(_WAV_ReadFMTChunk(s))
                return 1;
            fmt = 1;
        } else if(!data && _WAV_TagCmp(cur_tag, "data")) {
            if(_WAV_ReadDATAChunk(s))
                return 1;
            data = 1;
        } else if(_WAV_TagCmp(cur_tag, "LIST")) {
            if(_WAV_ReadLISTChunk(s))
                return 1;
        } else if(_WAV_TagCmp(cur_tag, "fact")) {
            if(_WAV_ReadFACTChunk(s))
                return 1;
        } else {
            uint32_t len;
            if(_MIOPeekBytes(s, &len, 4) != 4)
                return 1;
            MIO_WARNING("Unknown chunk [%.4s] with length [%u]", cur_tag, len);
            if(_WAV_ReadChunkUnknown(s))
                return 1;
        }

        if(!s->eof && _MIOReadBytes4(s, cur_tag))
            return 1;
    }

    if(_MIOSeekToOffset(s, s->wav.data.offset))
        return 1;

    return 0;
}

#ifdef _WIN32
# undef _CRT_SECURE_NO_WARNINGS
#endif

#endif //MEDIA_IO_IMPLEMENTATION

#endif //MEDIA_IO_H
