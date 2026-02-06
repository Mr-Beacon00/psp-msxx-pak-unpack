#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <direct.h>

// get index name by reading line number
char *get_index_name(const char *filename, int line_number) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        perror("failed to open file");
        return NULL;
    }
    char buffer[128];
    int current_line = 1;
    while (fgets(buffer, sizeof(buffer), file)) {
        if (current_line == line_number) {
            buffer[strcspn(buffer, "\n")] = '\0'; // Remove newline character
            char *result = strdup(buffer);
            fclose(file);
            return result;
        }
        current_line++;
    }

    if (current_line < line_number) {
        printf("line %d not exist in %s\n", line_number, filename);
    }
    fclose(file);
    return NULL;
}

// read 4 bytes from file
uint32_t read_uint32(FILE *file) {
    uint32_t value;
    fread(&value, sizeof(uint32_t), 1, file);
    return value;
}

void getFilename(const char *path, char *filename) {
    const char *lastSeparator = strrchr(path, '/');
    if (lastSeparator == NULL) {
        lastSeparator = strrchr(path, '\\');
    }

    if (lastSeparator != NULL) {
        strcpy(filename, lastSeparator + 1);
    } else {
        strcpy(filename, path);
    }
}

void replaceDots(char *str) {
    for (int i = 0; str[i] != '\0'; i++) {
        if (str[i] == '.') {
            str[i] = '_';
        }
    }
}

// extract pak
void pakExtract(const char *filename, char *outputPath) {
    FILE *file = fopen(filename, "rb");
    if (!file) {
        perror("failed to open pak file");
        return;
    }

    // how many files in this pak
    fseek(file, 0x0c, SEEK_SET);
    uint32_t file_count = read_uint32(file);
    // printf("total files count: %u\n", file_count);
    char filename_nopath[128]; // ../COMMON.PAK to COMMON.PAK
    char stageName[16]; // MS7MST0303
    char combinedPath[256]; // output/yarr.bin
    char output_filename[64]; // chr_AREASWITCH.bin
    getFilename(filename, filename_nopath);
    if (!outputPath) { // if didn't set output path
        replaceDots(filename_nopath); // replace . to _
        outputPath = filename_nopath; // target file name is output path
    }
    _mkdir(outputPath);
    for (uint32_t i = 0; i < file_count; ++i) {
        fseek(file, 0x10 + i * 0x10, SEEK_SET); // file info start
        uint32_t file_type = read_uint32(file); // 0x01 cmp_ | 0x02 anm_ | 0x03 frm_ | 0x04 chr_ | etc...
        uint32_t file_attribute = read_uint32(file); // string index, type or something
        uint32_t start_address = read_uint32(file); // target starts from here
        uint32_t file_size = read_uint32(file); // how big is the target file
        char *line_content = NULL; // line content from index txt
        char *prefix = NULL; // cmp_ | anm_ | frm_ | chr_ | etc...
        char *mapType = NULL; // map_inf.bin or map_tbl.bin
        switch (file_type) {
        case 0x01: prefix = "cmp"; break; // cmp: tile position data
            case 0x02: prefix = "anm"; break; // anm: tile animation data?
            case 0x03: prefix = "frm"; break; // frm: unknown
            case 0x04: prefix = "chr"; break; // chr: tile data
            case 0x05:
                // obj_pal
                line_content = get_index_name("0_index.txt", file_attribute + 1);
                snprintf(output_filename, sizeof(output_filename), "%s", line_content);
                free(line_content);
                break;
            case 0x06: snprintf(output_filename, sizeof(output_filename), "ms4_data.bin"); break; // unknown
            case 0x07: snprintf(output_filename, sizeof(output_filename), "ms4_scrl.bin"); break; // unknown
            case 0x08: snprintf(output_filename, sizeof(output_filename), "fix_tex.bin"); break; // GUI fonts
            case 0x09: snprintf(output_filename, sizeof(output_filename), "sebank%d.acx", file_attribute); break; // acx sound bank (contain adx)
            case 0x0a: snprintf(output_filename, sizeof(output_filename), "voice.acx"); break; // acx sound bank (contain adx)
            case 0x0b:
                // Stage Attribute (Terrain data)
                strncpy(stageName, filename_nopath + 6, 4);
                snprintf(output_filename, sizeof(output_filename), "MS7_%s_Atr.bin", stageName);
                break;
            case 0x0c:
                // eset (Object layout)
                strncpy(stageName, filename_nopath + 6, 4);
                snprintf(output_filename, sizeof(output_filename), "eset_%s.bin", stageName);
                break;
            case 0x0d:
                // es2p (Object layout too?)
                strncpy(stageName, filename_nopath + 6, 4);
                snprintf(output_filename, sizeof(output_filename), "es2p_%s.bin", stageName);
                break;
            case 0x0e:
                // eset_sur (Object layout too?)
                strncpy(stageName, filename_nopath + 6, 4);
                snprintf(output_filename, sizeof(output_filename), "eset_sur%s.bin", stageName);
                break;
            case 0x0f: mapType = "inf"; break; // background loading distance?
            case 0x10: mapType = "tbl"; break; // unknown
            default:
                // unknown file type
                snprintf(output_filename, sizeof(output_filename), "%s_0x%02x_0x%08x.bin", filename_nopath, file_type, start_address);
                break;
        }

        if (prefix) {
            // objects name
            line_content = get_index_name("1_index.txt", file_attribute + 1);
            snprintf(output_filename, sizeof(output_filename), "%s_%s.bin", prefix, line_content);
            free(line_content);
        }

        if (mapType) {
            strncpy(stageName, filename_nopath + 0, 10);
            switch (file_attribute) {
                case 0x00:
                    snprintf(output_filename, sizeof(output_filename), "map_%sCH%s.bin", stageName, mapType);
                    break;
                case 0x01:
                    snprintf(output_filename, sizeof(output_filename), "map_%sBH%s.bin", stageName, mapType);
                    break;
                case 0x02:
                    snprintf(output_filename, sizeof(output_filename), "map_%sAH%s.bin", stageName, mapType);
                    break;
                default:
                    snprintf(output_filename, sizeof(output_filename), "map_%sUNKNOWN%s.bin", stageName, mapType);
                    printf("unknown stage\n");
                    break;
            }
        }
        snprintf(combinedPath, sizeof(combinedPath), "%s/%s", outputPath, output_filename);
        printf("start address: 0x%u\n", start_address+10750628);
/*
        printf("file type 0x%08x\n", file_type);
        printf("file attribute 0x%08x\n", file_attribute);

        printf("outname is %s\n", combinedPath);



        // extract start
        fseek(file, start_address, SEEK_SET);
        char *buffer = (char *)malloc(file_size);
        if (buffer) {
            fread(buffer, 1, file_size, file);

            // write file
            FILE *output_file = fopen(combinedPath, "wb");
            if (output_file) {
                fwrite(buffer, 1, file_size, output_file);
                fclose(output_file);
                printf("Extracted: %s\n", combinedPath);
                printf("file size: %u bytes\n", file_size);
            } else {
                perror("output failed");
            }

            free(buffer);
        } else {
            perror("empty output buffer");
        }
        // extract end
        */
    }

    fclose(file);
}


int main(int argc, char *argv[]) {
    if (!argv[1] || argc > 3) {
        fprintf(stderr, "Usage: %s <pak file> [output dir]\n", argv[0]);
        return 1;
    }
    pakExtract(argv[1], argv[2]);
    return 0;
}
