import os
import re
import sys

from PIL import Image, ImageChops
import pymupdf


CHECKS = 0
FAILURES = 0


def check(condition, message):
    global CHECKS, FAILURES
    CHECKS += 1
    if not condition:
        FAILURES += 1
        print("FAIL: " + message)


def read_bytes(outdir, name):
    with open(os.path.join(outdir, name), "rb") as handle:
        return handle.read()


def exists(outdir, name):
    return os.path.exists(os.path.join(outdir, name))


def normalize_text(text):
    return text.replace("\u2018", "`").replace("\u2019", "'")


def pdf_lines(doc, index):
    text = normalize_text(doc[index].get_text())
    return [line for line in text.split("\n") if line != ""]


def validate_pdf_structure(outdir, name):
    data = read_bytes(outdir, name)
    tag = name

    check(data.startswith(b"%PDF-1.4\n"), tag + ": header is %PDF-1.4")
    check(data.rstrip().endswith(b"%%EOF"), tag + ": ends with %%EOF")

    match = re.search(rb"startxref\n(\d+)\n%%EOF\s*$", data)
    check(match is not None, tag + ": startxref block")
    if match is None:
        return None
    xref_pos = int(match.group(1))
    check(0 < xref_pos < len(data), tag + ": startxref offset in range")
    if not (0 < xref_pos < len(data)):
        return None

    tail = data[xref_pos:]
    check(tail.startswith(b"xref\n"), tag + ": xref keyword at startxref")
    header = re.match(rb"xref\n0 (\d+)\n", tail)
    check(header is not None, tag + ": xref subsection header")
    if header is None:
        return None
    size = int(header.group(1))
    check(size >= 6, tag + ": xref size >= 6")
    pos = header.end()

    entries = []
    for index in range(size):
        entry = tail[pos:pos + 20]
        check(len(entry) == 20 and entry.endswith(b"\n"),
              tag + ": xref entry %d has fixed width" % index)
        if len(entry) != 20:
            return None
        offset_text = entry[0:10]
        generation_text = entry[11:16]
        kind = entry[17:18]
        check(offset_text.isdigit() and generation_text.isdigit(),
              tag + ": xref entry %d is numeric" % index)
        check(entry[10:11] == b" " and entry[16:17] == b" " and entry[18:19] == b" ",
              tag + ": xref entry %d separators" % index)
        entries.append((int(offset_text), generation_text, kind))
        pos += 20

    check(entries[0][2] == b"f" and entries[0][1] == b"65535"
          and entries[0][0] == 0, tag + ": free entry for object 0")
    for index in range(1, size):
        offset, generation, kind = entries[index]
        check(kind == b"n" and generation == b"00000",
              tag + ": object %d is in use" % index)
        expected = ("%d 0 obj\n" % index).encode("ascii")
        check(data[offset:offset + len(expected)] == expected,
              tag + ": xref offset of object %d points to its header" % index)

    trailer = tail[pos:]
    expected_trailer = (f"trailer\n<< /Size {size} /Root 1 0 R >>\n"
                        f"startxref\n{xref_pos}\n%%EOF\n").encode("ascii")
    check(trailer.startswith(expected_trailer), tag + ": trailer and startxref")

    pages_match = re.search(
        rb"2 0 obj\n<< /Type /Pages /Count (\d+) /Kids \[([^\]]*)\] >>\nendobj\n",
        data)
    check(pages_match is not None, tag + ": page tree object 2")
    if pages_match is None:
        return None
    page_count = int(pages_match.group(1))
    kids = [int(value) for value in
            re.findall(rb"(\d+) 0 R", pages_match.group(2))]
    check(len(kids) == page_count, tag + ": Kids count matches Count")
    check(size == 4 + 2 * page_count, tag + ": xref size matches page count")

    stream_lengths = []
    for page_number, kid in enumerate(kids):
        expected_id = 4 + 2 * page_number
        check(kid == expected_id, tag + ": kid %d id" % page_number)
        page_pattern = ("%d 0 obj\n<< /Type /Page /Parent 2 0 R "
                        "/MediaBox \\[0 0 (\\d+) (\\d+)\\] "
                        "/Resources << /Font << /F1 3 0 R >> >> "
                        "/Contents (\\d+) 0 R >>\nendobj\n" % kid).encode("ascii")
        page_match = re.search(page_pattern, data)
        check(page_match is not None, tag + ": page object %d layout" % kid)
        if page_match is None:
            continue
        content_id = int(page_match.group(3))
        check(content_id == kid + 1, tag + ": content id for page %d" % kid)
        stream_header = ("%d 0 obj\n<< /Length (\\d+) >>\nstream\n"
                         % content_id).encode("ascii")
        stream_match = re.search(stream_header, data)
        check(stream_match is not None, tag + ": content stream %d header" % content_id)
        if stream_match is not None:
            length = int(stream_match.group(1))
            stream_start = stream_match.end()
            stream_end = stream_start + length
            check(data[stream_end:stream_end + 11] == b"\nendstream\n",
                  tag + ": stream %d length matches endstream" % content_id)
            check(b"ET\n" in data[stream_start:stream_end],
                  tag + ": stream %d is a text content stream" % content_id)
            stream_lengths.append(length)

    check(len(stream_lengths) == page_count, tag + ": every page has a content stream")
    return page_count


def open_pdf(outdir, name):
    return pymupdf.open(os.path.join(outdir, name))


def png_info(outdir, name):
    image = Image.open(os.path.join(outdir, name))
    image.load()
    return image


def jpeg_info(outdir, name):
    data = read_bytes(outdir, name)
    check(data.startswith(b"\xff\xd8"), name + ": JPEG SOI marker")
    check(data.endswith(b"\xff\xd9"), name + ": JPEG EOI marker")
    image = Image.open(os.path.join(outdir, name))
    image.load()
    check(image.format == "JPEG", name + ": Pillow decodes JPEG format")
    return image


def ink_bbox(image, background=None, threshold=0):
    rgb = image.convert("RGB")
    if background is None:
        background = rgb.getpixel((0, 0))
    diff = ImageChops.difference(rgb, Image.new("RGB", rgb.size, background))
    gray = diff.convert("L")
    if threshold > 0:
        gray = gray.point(lambda value: 255 if value > threshold else 0)
    return gray.getbbox()


def check_dpi(image, expected, name):
    dpi = image.info.get("dpi")
    check(dpi is not None, name + ": dpi present")
    if dpi is None:
        return
    check(abs(dpi[0] - expected) < 0.1 and abs(dpi[1] - expected) < 0.1,
          name + ": dpi %r close to %r" % (dpi, expected))


def check_palette(image, expected, name, color_count):
    check(image.mode == "P", name + ": PNG palette mode")
    palette = image.getpalette()
    check(palette is not None and palette[:6] == expected,
          name + ": palette first two colors %r" % (palette[:6] if palette else None,))
    colors = image.getcolors(1 << 20)
    check(colors is not None and len(colors) == color_count,
          name + ": uses exactly %d colors" % color_count)


def check_white_black_png(outdir, name, size, dpi, ink_count=2):
    image = png_info(outdir, name)
    check(image.format == "PNG", name + ": PNG format")
    check(image.size == size, name + ": size %r == %r" % (image.size, size))
    check_palette(image, [255, 255, 255, 0, 0, 0], name, ink_count)
    check_dpi(image, dpi, name)
    return image


def check_text_bbox(bbox, expected, tolerance, name):
    check(bbox is not None, name + ": ink present")
    if bbox is None:
        return
    for index, label in enumerate(("minx", "miny", "maxx", "maxy")):
        check(abs(bbox[index] - expected[index]) <= tolerance,
              "%s: %s %d within %d of %d" % (name, label, bbox[index], tolerance,
                                             expected[index]))


BASIC_LINES = [
    "Hello, World!",
    "Invoice #100 (test) \\ end",
    "Special: ~!@#$%^&*()_+[]{}|;:',.<>/?`\"",
    "Non printable: ?????",
]


def validate_basic(outdir):
    for tag in ("basic", "basic_legacy"):
        pdf_name = tag + ".pdf"
        pages = validate_pdf_structure(outdir, pdf_name)
        check(pages == 1, pdf_name + ": 1 page")
        doc = open_pdf(outdir, pdf_name)
        check(doc.page_count == 1, pdf_name + ": PyMuPDF page count")
        check(tuple(doc[0].rect) == (0.0, 0.0, 595.0, 842.0),
              pdf_name + ": A4 MediaBox")
        check(pdf_lines(doc, 0) == BASIC_LINES, pdf_name + ": extracted text")
        doc.close()

        raw = read_bytes(outdir, pdf_name)
        check(b"/F1 9 Tf" in raw, pdf_name + ": 9pt Courier font")
        check(b"1 0 0 1 9.00 801 Tm\n(Hello, World!) Tj" in raw,
              pdf_name + ": first line position")
        check(b"(Invoice #100 \\(test\\) \\\\ end) Tj" in raw,
              pdf_name + ": parentheses and backslash escaped")
        check(b"(Non printable: ?????) Tj" in raw,
              pdf_name + ": non-printable bytes replaced")
        check(b"0.0000 0.0000 0.0000 rg" in raw, pdf_name + ": black text color")
        check(b"1.0000 1.0000 1.0000 rg" in raw, pdf_name + ": white background color")

        png_name = tag + ".png"
        image = check_white_black_png(outdir, png_name, (1653, 2339), 200.0)
        check(ink_bbox(image, threshold=0) == (27, 91, 627, 218),
              png_name + ": ink bbox %r" % (ink_bbox(image),))

        jpeg_name = tag + ".jpeg"
        jpeg = jpeg_info(outdir, jpeg_name)
        check(jpeg.mode == "RGB", jpeg_name + ": RGB mode")
        check(jpeg.size == (1653, 2339), jpeg_name + ": size")
        corner = jpeg.convert("RGB").getpixel((0, 0))
        check(all(channel > 240 for channel in corner), jpeg_name + ": white background")
        check_text_bbox(ink_bbox(jpeg, threshold=60), (27, 91, 627, 218), 4, jpeg_name)
        low = jpeg.convert("L").getextrema()[0]
        check(low < 40, jpeg_name + ": has dark text pixels")


def validate_empty(outdir):
    for tag in ("empty0", "empty1", "empty_null"):
        pdf_name = tag + ".pdf"
        check(validate_pdf_structure(outdir, pdf_name) == 1, pdf_name + ": 1 blank page")
        doc = open_pdf(outdir, pdf_name)
        check(doc.page_count == 1, pdf_name + ": page count")
        check(doc[0].get_text().strip() == "", pdf_name + ": no text")
        check(tuple(doc[0].rect) == (0.0, 0.0, 595.0, 842.0), pdf_name + ": A4")
        doc.close()

        png_name = tag + ".png"
        image = check_white_black_png(outdir, png_name, (1653, 2339), 200.0, ink_count=1)
        check(image.convert("RGB").getextrema() == ((255, 255), (255, 255), (255, 255)),
              png_name + ": all white")
        check(ink_bbox(image) is None, png_name + ": no ink")

        jpeg_name = tag + ".jpeg"
        jpeg = jpeg_info(outdir, jpeg_name)
        check(jpeg.mode == "RGB" and jpeg.size == (1653, 2339), jpeg_name + ": RGB size")
        check(jpeg.convert("RGB").getextrema() == ((255, 255), (255, 255), (255, 255)),
              jpeg_name + ": all white")
        check(ink_bbox(jpeg, threshold=30) is None, jpeg_name + ": no ink")


def validate_page_boundaries(outdir):
    expected = {
        "bound60.pdf": [60],
        "bound61.pdf": [60, 1],
        "bound120.pdf": [60, 60],
        "bound121.pdf": [60, 60, 1],
    }
    for name, counts in expected.items():
        check(validate_pdf_structure(outdir, name) == len(counts), name + ": page count")
        doc = open_pdf(outdir, name)
        check(doc.page_count == len(counts), name + ": PyMuPDF page count")
        first_line = 1
        for index, count in enumerate(counts):
            lines = pdf_lines(doc, index)
            check(len(lines) == count, "%s p%d: %d lines (got %d)"
                  % (name, index + 1, count, len(lines)))
            if lines:
                check(lines[0] == "Line %d" % first_line,
                      "%s p%d: first line" % (name, index + 1))
                check(lines[-1] == "Line %d" % (first_line + count - 1),
                      "%s p%d: last line" % (name, index + 1))
            first_line += count
        doc.close()

    image = check_white_black_png(outdir, "bound60_png.png", (1653, 2339), 200.0)
    bbox = ink_bbox(image)
    check(bbox is not None and bbox[0] == 27 and abs(bbox[1] - 91) <= 2
          and bbox[2] > 120 and bbox[3] > 2040,
          "bound60_png.png: full page text bbox %r" % (bbox,))
    check(not exists(outdir, "bound60_png_p1.png"), "bound60_png_p1.png absent")

    for page in (1, 2):
        name = "bound61_png_p%d.png" % page
        check_white_black_png(outdir, name, (1653, 2339), 200.0)
    check(not exists(outdir, "bound61_png.png"), "bound61_png.png absent")
    p2 = png_info(outdir, "bound61_png_p2.png")
    bbox = ink_bbox(p2)
    check(bbox is not None and bbox[0] == 27 and bbox[1] == 91
          and 100 <= bbox[2] <= 140 and bbox[3] <= 120,
          "bound61_png_p2.png: only line 61 at top, bbox %r" % (bbox,))
    p1 = png_info(outdir, "bound61_png_p1.png")
    bbox = ink_bbox(p1)
    check(bbox is not None and bbox[3] > 2040 and bbox[3] < 2339,
          "bound61_png_p1.png: 60 lines, bbox %r" % (bbox,))

    for page in (1, 2, 3):
        check_white_black_png(outdir, "bound121_png_p%d.png" % page, (1653, 2339), 200.0)
    check(not exists(outdir, "bound121_png.png"), "bound121_png.png absent")
    p3 = png_info(outdir, "bound121_png_p3.png")
    bbox = ink_bbox(p3)
    check(bbox is not None and bbox[1] == 91 and bbox[3] <= 120,
          "bound121_png_p3.png: only line 121 at top, bbox %r" % (bbox,))

    for page in (1, 2):
        name = "bound61_jpeg_p%d.jpeg" % page
        jpeg = jpeg_info(outdir, name)
        check(jpeg.mode == "RGB" and jpeg.size == (1653, 2339), name + ": size")
        bbox = ink_bbox(jpeg, threshold=60)
        if page == 2:
            check(bbox is not None and bbox[1] <= 95 and bbox[3] <= 120,
                  name + ": only line 61 at top, bbox %r" % (bbox,))
        else:
            check(bbox is not None and bbox[3] > 2040, name + ": 60 lines")
    check(not exists(outdir, "bound61_jpeg.jpeg"), "bound61_jpeg.jpeg absent")

    for page in (1, 2, 3):
        name = "bound121_jpeg_p%d.jpeg" % page
        jpeg = jpeg_info(outdir, name)
        check(jpeg.mode == "RGB" and jpeg.size == (1653, 2339), name + ": size")
        if page == 3:
            bbox = ink_bbox(jpeg, threshold=60)
            check(bbox is not None and bbox[1] <= 95 and bbox[3] <= 120,
                  name + ": only line 121 at top, bbox %r" % (bbox,))
    check(not exists(outdir, "bound121_jpeg.jpeg"), "bound121_jpeg.jpeg absent")


def validate_large(outdir):
    name = "large.pdf"
    check(validate_pdf_structure(outdir, name) == 11, name + ": 11 pages")
    doc = open_pdf(outdir, name)
    check(doc.page_count == 11, name + ": PyMuPDF page count")
    for index in range(11):
        lines = pdf_lines(doc, index)
        expected_count = 60 if index < 10 else 5
        check(len(lines) == expected_count, "%s p%d: line count" % (name, index + 1))
        check(lines[0] == "Line %d" % (index * 60 + 1),
              "%s p%d: first line" % (name, index + 1))
        check(lines[-1] == "Line %d" % (index * 60 + expected_count),
              "%s p%d: last line" % (name, index + 1))
    doc.close()

    for page in range(1, 12):
        png_name = "large_png_p%d.png" % page
        check_white_black_png(outdir, png_name, (600, 800), 200.0)
        jpeg_name = "large_jpeg_p%d.jpeg" % page
        jpeg = jpeg_info(outdir, jpeg_name)
        check(jpeg.mode == "RGB" and jpeg.size == (600, 800),
              jpeg_name + ": RGB 600x800")
    check(not exists(outdir, "large_png.png"), "large_png.png absent")
    check(not exists(outdir, "large_jpeg.jpeg"), "large_jpeg.jpeg absent")

    last = png_info(outdir, "large_png_p11.png")
    bbox = ink_bbox(last)
    check(bbox is not None and bbox[0] == 27 and bbox[1] == 91
          and 100 <= bbox[2] <= 160 and 220 <= bbox[3] <= 260,
          "large_png_p11.png: five lines bbox %r" % (bbox,))
    first = png_info(outdir, "large_png_p1.png")
    bbox = ink_bbox(first)
    check(bbox is not None and bbox[3] >= 799, "large_png_p1.png: clipped at bottom")
    jpeg_last = jpeg_info(outdir, "large_jpeg_p11.jpeg")
    bbox = ink_bbox(jpeg_last, threshold=60)
    check(bbox is not None and bbox[1] <= 95 and 220 <= bbox[3] <= 260,
          "large_jpeg_p11.jpeg: five lines bbox %r" % (bbox,))


def validate_long_text(outdir):
    expected_long = "BEGIN" + "x" * 95
    name = "long.pdf"
    validate_pdf_structure(outdir, name)
    doc = open_pdf(outdir, name)
    check(doc[0].get_text().strip() == expected_long,
          name + ": truncated to 100 columns")
    doc.close()
    raw = read_bytes(outdir, name)
    check(b"ENDTAIL" not in raw, name + ": tail beyond column 100 dropped")
    check(("(%s) Tj" % expected_long).encode("ascii") in raw, name + ": exact content")

    image = check_white_black_png(outdir, "long.png", (1653, 2339), 200.0)
    check_palette(image, [255, 255, 255, 0, 0, 0], "long.png", 2)
    bbox = ink_bbox(image)
    check(bbox == (27, 95, 1623, 113), "long.png: 100 columns of ink, bbox %r" % (bbox,))
    jpeg = jpeg_info(outdir, "long.jpeg")
    check(jpeg.mode == "RGB" and jpeg.size == (1653, 2339), "long.jpeg: size")
    bbox = ink_bbox(jpeg, threshold=60)
    check_text_bbox(bbox, (27, 95, 1623, 113), 4, "long.jpeg")

    trunc_expected = "0123456789"
    name = "trunc.pdf"
    doc = open_pdf(outdir, name)
    check(doc[0].get_text().strip() == trunc_expected, name + ": max_cols truncation")
    doc.close()
    image = check_white_black_png(outdir, "trunc.png", (1653, 2339), 200.0, ink_count=2)
    bbox = ink_bbox(image)
    check(bbox == (27, 95, 185, 113), "trunc.png: 10 columns of ink, bbox %r" % (bbox,))
    jpeg = jpeg_info(outdir, "trunc.jpeg")
    check(jpeg.mode == "RGB" and jpeg.size == (1653, 2339), "trunc.jpeg: size")
    bbox = ink_bbox(jpeg, threshold=60)
    check_text_bbox(bbox, (27, 95, 185, 113), 4, "trunc.jpeg")


def validate_custom(outdir):
    name = "custom.pdf"
    check(validate_pdf_structure(outdir, name) == 2, name + ": 2 pages")
    raw = read_bytes(outdir, name)
    check(raw.count(b"/MediaBox [0 0 400 300]") == 2, name + ": custom MediaBox")
    check(raw.count(b"0.0000 0.0000 1.0000 rg") == 2, name + ": blue background per page")
    check(raw.count(b"1.0000 0.0000 0.0000 rg") == 2, name + ": red text per page")
    check(raw.count(b"/F1 12 Tf") == 2, name + ": 12pt font per page")
    check(b"q\n0.0000 0.0000 1.0000 rg\n0 0 400 300 re\nf\nQ\n"
          b"1.0000 0.0000 0.0000 rg\nBT\n/F1 12 Tf\n" in raw,
          name + ": background painted before text")
    check(b"1 0 0 1 182.00 268 Tm\n(Alpha) Tj" in raw,
          name + ": centred Alpha position")
    check(b"1 0 0 1 160.40 10 Tm\n(Page 1 of 2) Tj" in raw,
          name + ": page 1 footer position and label")
    check(b"1 0 0 1 174.80 268 Tm\n(Foxtrot) Tj" in raw,
          name + ": centred Foxtrot on page 2")
    check(b"1 0 0 1 160.40 10 Tm\n(Page 2 of 2) Tj" in raw,
          name + ": page 2 footer label")

    doc = open_pdf(outdir, name)
    check(doc.page_count == 2, name + ": PyMuPDF page count")
    for index in range(2):
        check(tuple(doc[index].rect) == (0.0, 0.0, 400.0, 300.0),
              "%s p%d: 400x300 rect" % (name, index + 1))
    check(pdf_lines(doc, 0) == ["Alpha", "Bravo", "Charlie", "Delta", "Echo",
                                "Page 1 of 2"], name + ": page 1 text")
    check(pdf_lines(doc, 1) == ["Foxtrot", "Golf", "Page 2 of 2"],
          name + ": page 2 text")
    doc.close()

    for page in (1, 2):
        png_name = "custom_p%d.png" % page
        image = png_info(outdir, png_name)
        check(image.format == "PNG" and image.size == (800, 600),
              png_name + ": PNG 800x600")
        check_palette(image, [0, 0, 255, 255, 0, 0], png_name, 2)
        check_dpi(image, 100.0, png_name)
        bbox = ink_bbox(image, background=(0, 0, 255))
        check(bbox is not None, png_name + ": red ink present")
        if bbox is not None:
            check(abs((bbox[0] + bbox[2]) / 2.0 - 400.0) <= 8.0,
                  png_name + ": horizontally centred, bbox %r" % (bbox,))
            check(20 <= bbox[1] <= 40, png_name + ": first line at top, bbox %r" % (bbox,))
            check(570 <= bbox[3] <= 598, png_name + ": footer in bottom margin, bbox %r" % (bbox,))
        rgb = image.convert("RGB")
        check(rgb.getpixel((0, 0)) == (0, 0, 255), png_name + ": blue background corner")
        rows = []
        for y in range(600):
            if rgb.getpixel((400, y)) != (0, 0, 255):
                rows.append(y)
        check(len(rows) > 0, png_name + ": ink on centre column")
        check(not any(130 < y < 570 for y in rows),
              png_name + ": blank band between text and footer")

        jpeg_name = "custom_p%d.jpeg" % page
        jpeg = jpeg_info(outdir, jpeg_name)
        check(jpeg.mode == "RGB" and jpeg.size == (800, 600), jpeg_name + ": size")
        rgb = jpeg.convert("RGB")
        corner = rgb.getpixel((0, 0))
        check(corner[2] > 180 and corner[0] < 80 and corner[1] < 80,
              jpeg_name + ": blue background corner %r" % (corner,))
        pixels = rgb.load()
        min_x, min_y, max_x, max_y = 800, 600, -1, -1
        red_count = 0
        for y in range(600):
            for x in range(800):
                red, green, blue = pixels[x, y]
                if red > 120 and green < 80 and blue < 80:
                    red_count += 1
                    min_x = min(min_x, x)
                    max_x = max(max_x, x)
                    min_y = min(min_y, y)
                    max_y = max(max_y, y)
        check(red_count > 100, jpeg_name + ": red text pixels present")
        check(abs((min_x + max_x) / 2.0 - 400.0) <= 15.0,
              jpeg_name + ": horizontally centred")
        check(20 <= min_y <= 40, jpeg_name + ": first line at top")
        check(570 <= max_y <= 598, jpeg_name + ": footer in bottom margin")

    check(read_bytes(outdir, "custom_p1.png") != read_bytes(outdir, "custom_p2.png"),
          "custom_p1.png differs from custom_p2.png")
    check(read_bytes(outdir, "custom_p1.jpeg") != read_bytes(outdir, "custom_p2.jpeg"),
          "custom_p1.jpeg differs from custom_p2.jpeg")
    check(not exists(outdir, "custom.png"), "custom.png absent")
    check(not exists(outdir, "custom.jpeg"), "custom.jpeg absent")
    check(not exists(outdir, "custom_p1.pdf"), "custom_p1.pdf absent")


def validate_alignment(outdir):
    pdf_x = {"align_left.pdf": b"1 0 0 1 10.00 280 Tm\n(ALIGN) Tj",
             "align_center.pdf": b"1 0 0 1 185.00 280 Tm\n(ALIGN) Tj",
             "align_right.pdf": b"1 0 0 1 360.00 280 Tm\n(ALIGN) Tj"}
    png_centers = {"align_left.png": 33.0, "align_center.png": 200.0,
                   "align_right.png": 367.0}
    for name, snippet in pdf_x.items():
        check(validate_pdf_structure(outdir, name) == 1, name + ": 1 page")
        raw = read_bytes(outdir, name)
        check(b"/MediaBox [0 0 400 300]" in raw, name + ": MediaBox")
        check(b"/F1 10 Tf" in raw, name + ": font size")
        check(snippet in raw, name + ": exact Tm x position")
        doc = open_pdf(outdir, name)
        check(doc[0].get_text().strip() == "ALIGN", name + ": text")
        doc.close()

    for name, center in png_centers.items():
        image = check_white_black_png(outdir, name, (400, 200), 100.0)
        bbox = ink_bbox(image)
        check(bbox is not None, name + ": ink present")
        if bbox is None:
            continue
        actual_center = (bbox[0] + bbox[2]) / 2.0
        check(abs(actual_center - center) <= 10.0,
              "%s: ink centre %.1f within 10 of %.1f (bbox %r)"
              % (name, actual_center, center, bbox))
        check(14 <= bbox[1] <= 30, name + ": top line y, bbox %r" % (bbox,))
        check(bbox[3] <= 40, name + ": single line, bbox %r" % (bbox,))
        check(30 <= bbox[2] - bbox[0] <= 40, name + ": 5-char width, bbox %r" % (bbox,))

    left = ink_bbox(png_info(outdir, "align_left.png"))
    center = ink_bbox(png_info(outdir, "align_center.png"))
    right = ink_bbox(png_info(outdir, "align_right.png"))
    check(left is not None and center is not None and right is not None
          and left[0] < center[0] < right[0], "alignment x ordering")

    expected_top = {"left": (15, 17, 54, 26), "center": (181, 17, 220, 26),
                    "right": (347, 17, 386, 26)}
    for alignment in ("left", "center", "right"):
        name = "align_pn_%s.pdf" % alignment
        check(validate_pdf_structure(outdir, name) == 1, name + ": 1 page")
        raw = read_bytes(outdir, name)
        check(b"1 0 0 1 167.00 5 Tm\n(Page 1 of 1) Tj" in raw,
              name + ": footer centred in bottom margin")
        doc = open_pdf(outdir, name)
        check(pdf_lines(doc, 0) == ["ALIGN", "Page 1 of 1"], name + ": text")
        doc.close()

        png_name = "align_pn_%s.png" % alignment
        image = check_white_black_png(outdir, png_name, (400, 200), 100.0)
        rgb = image.convert("RGB")
        background = rgb.getpixel((0, 0))
        diff = ImageChops.difference(
            rgb, Image.new("RGB", rgb.size, background)).convert("L")
        top = diff.crop((0, 0, 400, 120)).getbbox()
        bottom = diff.crop((0, 150, 400, 200)).getbbox()
        check(top == expected_top[alignment],
              png_name + ": aligned line bbox %r" % (top,))
        check(bottom is not None
              and abs((bottom[0] + bottom[2]) / 2.0 - 200.0) <= 3.0
              and bottom[1] + 150 >= 180 and bottom[3] + 150 <= 200,
              png_name + ": footer centred at bottom, bbox %r" % (bottom,))


def validate_jpeg_quality_and_dpi(outdir):
    sizes = {}
    tables = {}
    for quality in (1, 50, 100):
        name = "quality_%d.jpeg" % quality
        image = jpeg_info(outdir, name)
        check(image.mode == "RGB" and image.size == (800, 600), name + ": RGB 800x600")
        sizes[quality] = os.path.getsize(os.path.join(outdir, name))
        quantization = image.quantization
        tables[quality] = sum(sum(values) for values in quantization.values())
        if quality >= 50:
            low = image.convert("L").getextrema()[0]
            check(low < 80, name + ": dark text pixels present")
        bbox = ink_bbox(image)
        check(bbox is not None and bbox[0] <= 40, name + ": text at left margin")
    check(0 < sizes[1] < sizes[50] < sizes[100],
          "JPEG size increases with quality: %r" % (sizes,))
    check(tables[1] > tables[50] > tables[100],
          "JPEG quantization tables shrink with quality: %r" % (tables,))

    image = check_white_black_png(outdir, "dpi150.png", (640, 480), 150.0)
    bbox = ink_bbox(image)
    check(bbox is not None and bbox[0] <= 25 and bbox[1] <= 75
          and bbox[2] > 150 and bbox[3] > 150, "dpi150.png: text bbox %r" % (bbox,))

    image = check_white_black_png(outdir, "width_only.png", (500, 2339), 200.0)
    bbox = ink_bbox(image)
    check(bbox is not None and bbox[0] == 27 and bbox[1] == 91
          and 100 <= bbox[2] <= 300 and 200 <= bbox[3] <= 280,
          "width_only.png: 5 lines of text, bbox %r" % (bbox,))


def validate_thread_outputs(outdir):
    for thread in range(4):
        lines = ["Thread %d line %d" % (thread, index) for index in range(1, 6)]

        pdf_name = "thread_%d.pdf" % thread
        check(validate_pdf_structure(outdir, pdf_name) == 1, pdf_name + ": 1 page")
        doc = open_pdf(outdir, pdf_name)
        check(doc.page_count == 1, pdf_name + ": page count")
        check(tuple(doc[0].rect) == (0.0, 0.0, 595.0, 842.0), pdf_name + ": A4")
        check(pdf_lines(doc, 0) == lines, pdf_name + ": text")
        doc.close()

        for page in (1, 2, 3):
            png_name = "thread_png_%d_p%d.png" % (thread, page)
            image = check_white_black_png(outdir, png_name, (240, 160), 100.0)
            bbox = ink_bbox(image)
            check(bbox is not None, png_name + ": ink present")
            if page in (1, 2):
                check(bbox == (13, 45, 133, 73),
                      png_name + ": two lines of ink, bbox %r" % (bbox,))
            else:
                check(bbox == (13, 45, 133, 56),
                      png_name + ": one line of ink, bbox %r" % (bbox,))
            jpeg_name = "thread_jpeg_%d_p%d.jpeg" % (thread, page)
            jpeg = jpeg_info(outdir, jpeg_name)
            check(jpeg.mode == "RGB" and jpeg.size == (240, 160),
                  jpeg_name + ": RGB 240x160")

        check(not exists(outdir, "thread_png_%d.png" % thread),
              "thread_png_%d.png absent" % thread)
        check(not exists(outdir, "thread_jpeg_%d.jpeg" % thread),
              "thread_jpeg_%d.jpeg absent" % thread)

    thread_pdfs = [read_bytes(outdir, "thread_%d.pdf" % thread) for thread in range(4)]
    check(len(set(thread_pdfs)) == 4, "thread PDFs have distinct content")


def validate_no_leftovers(outdir, names):
    for name in names:
        check(not exists(outdir, name), name + ": absent")


def main():
    outdir = sys.argv[1] if len(sys.argv) > 1 else "test_output"
    if not os.path.isdir(outdir):
        print("output directory not found: " + outdir)
        return 2

    validate_basic(outdir)
    validate_empty(outdir)
    validate_page_boundaries(outdir)
    validate_large(outdir)
    validate_long_text(outdir)
    validate_custom(outdir)
    validate_alignment(outdir)
    validate_jpeg_quality_and_dpi(outdir)
    validate_thread_outputs(outdir)

    leftovers = ["badcfg.pdf", "badcfg.png", "badcfg.jpeg", "badcfg",
                 "inv_arg.pdf", "inv_arg.png", "inv_arg.jpeg",
                 "targetdir.pdf", "targetdir.png", "targetdir.jpeg",
                 "out.pdf", "blocked_png", "blocked_jpeg",
                 "alloc_pdf.pdf", "alloc_png1.png", "alloc_jpeg1.jpeg",
                 "bound60_png_p1.png", "long_p1.png", "trunc_p1.png",
                 "dpi150_p1.png", "width_only_p1.png"]
    for page in (1, 2, 3):
        leftovers += ["alloc_png3_p%d.png" % page, "alloc_jpeg3_p%d.jpeg" % page,
                      "blocked_png_p%d.png" % page, "blocked_jpeg_p%d.jpeg" % page]
    for fmt in range(3):
        leftovers.append("no_such_subdir_%d" % fmt)
    validate_no_leftovers(outdir, leftovers)

    print("Python validator: %d checks, %d failures" % (CHECKS, FAILURES))
    return 0 if FAILURES == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
