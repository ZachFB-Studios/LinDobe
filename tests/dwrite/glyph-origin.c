#define COBJMACROS
#include <windows.h>
#include <initguid.h>
#include <dwrite_2.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static HRESULT render(IDWriteFactory2 *factory, const DWRITE_GLYPH_RUN *run, BYTE *bitmap, RECT *bounds)
{
    const DWRITE_TEXTURE_TYPE type = DWRITE_TEXTURE_ALIASED_1x1;
    IDWriteGlyphRunAnalysis *analysis;
    HRESULT hr;

    hr = IDWriteFactory2_CreateGlyphRunAnalysis(factory, run, NULL, DWRITE_RENDERING_MODE_NATURAL,
            DWRITE_MEASURING_MODE_NATURAL, DWRITE_GRID_FIT_MODE_DEFAULT, DWRITE_TEXT_ANTIALIAS_MODE_GRAYSCALE,
            -0.25f, 32.0f, &analysis);
    if (FAILED(hr)) return hr;

    hr = IDWriteGlyphRunAnalysis_GetAlphaTextureBounds(analysis, type, bounds);
    if (SUCCEEDED(hr))
    {
        INT64 width = (INT64)bounds->right - bounds->left;
        INT64 height = (INT64)bounds->bottom - bounds->top;

        if (width <= 0 || width > 64 || height <= 0 || height > 64 || bounds->left < -64 || bounds->top < -64)
        {
            printf("Unexpected glyph bounds: (%ld,%ld)-(%ld,%ld)\n",
                    bounds->left, bounds->top, bounds->right, bounds->bottom);
            hr = E_FAIL;
        }
        else
            hr = IDWriteGlyphRunAnalysis_CreateAlphaTexture(analysis, type, bounds, bitmap, (UINT32)(width * height));
    }

    IDWriteGlyphRunAnalysis_Release(analysis);
    return hr;
}

int wmain(int argc, WCHAR **argv)
{
    IDWriteFactory2 *factory;
    IDWriteFontFile *font_file;
    IDWriteFontFace *face;
    const UINT32 characters[] = {'A', '^'};
    const FLOAT advances[] = {24.0f, 24.0f};
    DWRITE_GLYPH_OFFSET offsets[] = {{0.0f, 0.0f}, {NAN, 0.0f}};
    UINT16 indices[2];
    DWRITE_GLYPH_RUN run = {0};
    BYTE expected[4096] = {0}, actual[4096] = {0};
    RECT expected_bounds, actual_bounds;
    HRESULT hr;

    if (argc != 2)
    {
        fputs("Usage: glyph-origin.exe <path to a TrueType font>\n", stderr);
        return 1;
    }
    if (FAILED(hr = DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, &IID_IDWriteFactory2, (IUnknown **)&factory)) ||
            FAILED(hr = IDWriteFactory2_CreateFontFileReference(factory, argv[1], NULL, &font_file)) ||
            FAILED(hr = IDWriteFactory2_CreateFontFace(factory, DWRITE_FONT_FACE_TYPE_TRUETYPE,
                    1, &font_file, 0, DWRITE_FONT_SIMULATIONS_NONE, &face)) ||
            FAILED(hr = IDWriteFontFace_GetGlyphIndices(face, characters, 2, indices)))
    {
        printf("Could not initialize DirectWrite with the test font: %#lx\n", (unsigned long)hr);
        return 1;
    }

    run.fontFace = face;
    run.fontEmSize = 32.0f;
    run.glyphCount = 1;
    run.glyphIndices = indices;
    run.glyphAdvances = advances;
    run.glyphOffsets = offsets;

    hr = render(factory, &run, expected, &expected_bounds);
    if (FAILED(hr) || !memcmp(expected, actual, sizeof(expected)))
    {
        printf("Control glyph failed to render: %#lx\n", (unsigned long)hr);
        return 1;
    }

    run.glyphCount = 2;
    hr = render(factory, &run, actual, &actual_bounds);
    if (hr == E_INVALIDARG)
        puts("DirectWrite rejected the non-finite glyph origin.");
    else if (FAILED(hr) || !EqualRect(&expected_bounds, &actual_bounds) || memcmp(expected, actual, sizeof(expected)))
    {
        printf("The non-finite glyph changed the control glyph's bounds or bitmap: %#lx\n", (unsigned long)hr);
        return 1;
    }
    else
        puts("The valid glyph rendered unchanged alongside a non-finite origin.");

    offsets[1].advanceOffset = 0.0f;
    offsets[1].ascenderOffset = -500000000.0f;
    hr = render(factory, &run, actual, &actual_bounds);
    if (hr != E_INVALIDARG)
    {
        printf("Expected DirectWrite to reject oversized texture bounds, got %#lx.\n", (unsigned long)hr);
        return 1;
    }
    puts("DirectWrite rejected oversized texture bounds.");

    offsets[1].ascenderOffset = 2147483648.0f;
    memset(actual, 0, sizeof(actual));
    hr = render(factory, &run, actual, &actual_bounds);
    IDWriteFontFace_Release(face);
    IDWriteFontFile_Release(font_file);
    IDWriteFactory2_Release(factory);

    if (FAILED(hr) || !EqualRect(&expected_bounds, &actual_bounds) || memcmp(expected, actual, sizeof(expected)))
    {
        printf("The glyph with overflowing bounds changed the control glyph: %#lx.\n", (unsigned long)hr);
        return 1;
    }
    puts("The valid glyph rendered unchanged alongside a glyph whose translated bounds overflow.");
    return 0;
}
