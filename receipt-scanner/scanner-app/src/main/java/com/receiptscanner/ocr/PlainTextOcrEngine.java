package com.receiptscanner.ocr;

import com.receiptscanner.exception.OcrException;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Set;

/**
 * "OCR" engine for receipts that are already text (e.g. the test fixtures or
 * e-receipts). Lets the whole pipeline be tested without Tesseract.
 */
public class PlainTextOcrEngine extends AbstractFileOcrEngine {

    /** Creates an engine accepting {@code .txt} files. */
    public PlainTextOcrEngine() {
        super(Set.of("txt"));
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Plain text reader";
    }

    /** {@inheritDoc} */
    @Override
    protected String doExtract(Path file) throws OcrException {
        try {
            return Files.readString(file, StandardCharsets.UTF_8);
        } catch (IOException e) {
            throw new OcrException("Cannot read " + file + ": " + e.getMessage(), e);
        }
    }
}
