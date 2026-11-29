package com.receiptscanner.ocr;

import com.receiptscanner.exception.OcrException;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Locale;
import java.util.Set;

/**
 * Template for file-based OCR engines: checks the file exists, is readable
 * and has a supported extension, then delegates to {@link #doExtract(Path)}.
 */
public abstract class AbstractFileOcrEngine implements OcrEngine {

    private final Set<String> extensions;

    /**
     * Creates the engine.
     *
     * @param extensions lower-case file extensions (without dot) this engine accepts
     */
    protected AbstractFileOcrEngine(Set<String> extensions) {
        this.extensions = Set.copyOf(extensions);
    }

    /** {@inheritDoc} */
    @Override
    public boolean supports(Path file) {
        if (file == null || file.getFileName() == null) {
            return false;
        }
        String name = file.getFileName().toString().toLowerCase(Locale.ROOT);
        int dot = name.lastIndexOf('.');
        return dot >= 0 && extensions.contains(name.substring(dot + 1));
    }

    /** {@inheritDoc} */
    @Override
    public final String extractText(Path file) throws OcrException {
        if (file == null || !Files.isRegularFile(file)) {
            throw new OcrException("File not found: " + file);
        }
        if (!Files.isReadable(file)) {
            throw new OcrException("File is not readable: " + file);
        }
        if (!supports(file)) {
            throw new OcrException(getName() + " cannot read " + file.getFileName()
                    + " (supported: " + extensions + ")");
        }
        String text = doExtract(file);
        if (text == null || text.isBlank()) {
            throw new OcrException("No text could be recognized in " + file.getFileName());
        }
        return text;
    }

    /**
     * Performs the actual extraction on a validated file.
     *
     * @param file an existing, readable, supported file
     * @return the extracted text
     * @throws OcrException if extraction fails
     */
    protected abstract String doExtract(Path file) throws OcrException;
}
