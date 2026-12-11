#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <icon/icon_decode.h>

static UBYTE *read_file(const char *path, ULONG *size_out)
{
    FILE *file;
    long size;
    UBYTE *data;

    file = fopen(path, "rb");
    if (!file)
        return NULL;
    if (fseek(file, 0, SEEK_END) != 0 ||
        (size = ftell(file)) < 0 ||
        fseek(file, 0, SEEK_SET) != 0)
    {
        fclose(file);
        return NULL;
    }
    data = (UBYTE *)malloc((size_t)size);
    if (!data || fread(data, 1, (size_t)size, file) != (size_t)size)
    {
        free(data);
        fclose(file);
        return NULL;
    }
    fclose(file);
    *size_out = (ULONG)size;
    return data;
}

static int equal_text(const iTidy_IconTextLoc *left,
                      const iTidy_IconTextLoc *right,
                      const UBYTE *left_data,
                      const UBYTE *right_data)
{
    if (left->present != right->present ||
        left->text_size != right->text_size)
        return 0;
    return !left->present ||
        memcmp(left_data + left->text_offset,
               right_data + right->text_offset,
               left->text_size) == 0;
}

static int equal_blob(const UBYTE *left, ULONG left_size,
                      const UBYTE *right, ULONG right_size,
                      ULONG offset, ULONG length)
{
    return left_size >= offset + length &&
           right_size >= offset + length &&
           memcmp(left + offset, right + offset, length) == 0;
}

static int equal_indexed(const iTidy_IndexedImage *left,
                         const iTidy_IndexedImage *right)
{
    ULONG pixel_count =
        (ULONG)left->width * (ULONG)left->height;

    if (left->width != right->width ||
        left->height != right->height ||
        left->transparent_index != right->transparent_index ||
        left->palette_count != right->palette_count)
        return 0;
    if (pixel_count > 0 &&
        (!left->pixels || !right->pixels ||
         memcmp(left->pixels, right->pixels, pixel_count) != 0))
        return 0;
    if (left->palette_count > 0 &&
        (!left->palette || !right->palette ||
         memcmp(left->palette, right->palette,
                left->palette_count * sizeof(iTidy_RGB8)) != 0))
        return 0;
    return TRUE;
}

static int compare_icons(const iTidy_IconFile *left_file,
                         const iTidy_IconFile *right_file)
{
    iTidy_DecodedIcon left_decoded;
    iTidy_DecodedIcon right_decoded;
    iTidy_DecodedIcon left_classic;
    iTidy_DecodedIcon right_classic;
    iTidy_IconError left_error;
    iTidy_IconError right_error;
    ULONG i;
    const UBYTE *left_tooltype;
    const UBYTE *right_tooltype;
    ULONG left_length;
    ULONG right_length;
    int equal = TRUE;

    memset(&left_decoded, 0, sizeof(left_decoded));
    memset(&right_decoded, 0, sizeof(right_decoded));
    memset(&left_classic, 0, sizeof(left_classic));
    memset(&right_classic, 0, sizeof(right_classic));

    if (left_file->magic != right_file->magic ||
        left_file->version != right_file->version ||
        left_file->type != right_file->type ||
        left_file->gadget_width != right_file->gadget_width ||
        left_file->gadget_height != right_file->gadget_height ||
        left_file->gadget_flags != right_file->gadget_flags ||
        left_file->current_x != right_file->current_x ||
        left_file->current_y != right_file->current_y ||
        left_file->stack_size != right_file->stack_size ||
        left_file->has_gadget_render != right_file->has_gadget_render ||
        left_file->has_select_render != right_file->has_select_render ||
        left_file->has_drawer_data != right_file->has_drawer_data ||
        left_file->has_drawer_data2 != right_file->has_drawer_data2 ||
        left_file->has_tooltypes != right_file->has_tooltypes ||
        left_file->tooltypes_count != right_file->tooltypes_count)
        equal = FALSE;

    if (!equal_text(&left_file->default_tool,
                    &right_file->default_tool,
                    left_file->data, right_file->data) ||
        !equal_text(&left_file->tool_window,
                    &right_file->tool_window,
                    left_file->data, right_file->data))
        equal = FALSE;

    for (i = 0; equal && i < left_file->tooltypes_count; i++)
    {
        if (!icon_file_tooltype(left_file, i,
                &left_tooltype, &left_length) ||
            !icon_file_tooltype(right_file, i,
                &right_tooltype, &right_length) ||
            left_length != right_length ||
            memcmp(left_tooltype, right_tooltype, left_length) != 0)
            equal = FALSE;
    }

    if (left_file->has_drawer_data &&
        !equal_blob(left_file->data, left_file->size,
                    right_file->data, right_file->size,
                    left_file->drawer_data_offset,
                    ITIDY_ICON_DRAWERDATA_SIZE))
        equal = FALSE;
    if (left_file->has_drawer_data2 &&
        !equal_blob(left_file->data, left_file->size,
                    right_file->data, right_file->size,
                    left_file->drawer_data2_offset,
                    ITIDY_ICON_DRAWERDATA2_SIZE))
        equal = FALSE;

    if (left_file->normal.present &&
        (left_file->normal.width != right_file->normal.width ||
         left_file->normal.height != right_file->normal.height ||
         left_file->normal.depth != right_file->normal.depth ||
         left_file->normal.plane_pick !=
             right_file->normal.plane_pick ||
         left_file->normal.plane_onoff !=
             right_file->normal.plane_onoff ||
         left_file->normal.data_size != right_file->normal.data_size ||
         !equal_blob(left_file->data, left_file->size,
                     right_file->data, right_file->size,
                     left_file->normal.data_offset,
                     left_file->normal.data_size)))
        equal = FALSE;
    if (left_file->selected.present &&
        (left_file->selected.width != right_file->selected.width ||
         left_file->selected.height != right_file->selected.height ||
         left_file->selected.depth != right_file->selected.depth ||
         left_file->selected.plane_pick !=
             right_file->selected.plane_pick ||
         left_file->selected.plane_onoff !=
             right_file->selected.plane_onoff ||
         left_file->selected.data_size != right_file->selected.data_size ||
         !equal_blob(left_file->data, left_file->size,
                     right_file->data, right_file->size,
                     left_file->selected.data_offset,
                     left_file->selected.data_size)))
        equal = FALSE;

    if (left_file->extension_size != right_file->extension_size ||
        (left_file->extension_size > 0 &&
         !equal_blob(left_file->data, left_file->size,
                     right_file->data, right_file->size,
                     left_file->extension_offset,
                     left_file->extension_size)))
        equal = FALSE;

    left_error = icon_decode(left_file, ITIDY_ICON_REQ_BEST,
                             &left_decoded);
    right_error = icon_decode(right_file, ITIDY_ICON_REQ_BEST,
                              &right_decoded);
    if (left_error != right_error)
        equal = FALSE;
    if (left_error == ITIDY_ICON_OK &&
        (left_decoded.source_format != right_decoded.source_format ||
         left_decoded.frameless != right_decoded.frameless ||
         left_decoded.has_selected != right_decoded.has_selected ||
         !equal_indexed(&left_decoded.normal,
                        &right_decoded.normal) ||
         (left_decoded.has_selected &&
          !equal_indexed(&left_decoded.selected,
                         &right_decoded.selected))))
        equal = FALSE;

    left_error = icon_decode(left_file, ITIDY_ICON_REQ_CLASSIC,
                             &left_classic);
    right_error = icon_decode(right_file, ITIDY_ICON_REQ_CLASSIC,
                              &right_classic);
    if (left_error != right_error)
        equal = FALSE;
    if (left_error == ITIDY_ICON_OK &&
        (left_classic.frameless != right_classic.frameless ||
         left_classic.has_selected != right_classic.has_selected ||
         !equal_indexed(&left_classic.normal, &right_classic.normal) ||
         (left_classic.has_selected &&
          !equal_indexed(&left_classic.selected,
                         &right_classic.selected))))
        equal = FALSE;

    icon_decoded_free(&left_decoded);
    icon_decoded_free(&right_decoded);
    icon_decoded_free(&left_classic);
    icon_decoded_free(&right_classic);
    return equal;
}

int main(int argc, char **argv)
{
    UBYTE *left_data;
    UBYTE *right_data;
    ULONG left_size;
    ULONG right_size;
    iTidy_IconFile left_file;
    iTidy_IconFile right_file;
    iTidy_IconError error;
    int equal;

    if (argc != 3)
    {
        fprintf(stderr, "Usage: test_icon_semantic_compare <left.info> <right.info>\n");
        return 2;
    }

    left_data = read_file(argv[1], &left_size);
    right_data = read_file(argv[2], &right_size);
    if (!left_data || !right_data)
    {
        fprintf(stderr, "Unable to read input\n");
        free(left_data);
        free(right_data);
        return 2;
    }

    error = icon_file_parse(left_data, left_size, &left_file);
    if (error != ITIDY_ICON_OK)
    {
        fprintf(stderr, "Left parse failed: %s\n",
                icon_error_string(error));
        free(left_data);
        free(right_data);
        return 2;
    }
    error = icon_file_parse(right_data, right_size, &right_file);
    if (error != ITIDY_ICON_OK)
    {
        fprintf(stderr, "Right parse failed: %s\n",
                icon_error_string(error));
        free(left_data);
        free(right_data);
        return 2;
    }

    equal = compare_icons(&left_file, &right_file);
    free(left_data);
    free(right_data);
    if (!equal)
    {
        fprintf(stderr, "SEMANTIC MISMATCH: %s <> %s\n",
                argv[1], argv[2]);
        return 1;
    }
    printf("SEMANTIC MATCH\n");
    return 0;
}
