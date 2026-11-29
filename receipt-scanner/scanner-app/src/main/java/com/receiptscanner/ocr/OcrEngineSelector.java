package com.receiptscanner.ocr;

import com.receiptscanner.exception.OcrException;

import java.nio.file.Path;
import java.util.List;

/**
 * Picks the first registered {@link OcrEngine} able to read a given file.
 */
public class OcrEngineSelector {

    private final List<OcrEngine> engines;

    /**
     * Creates the selector.
     *
     * @param engines engines in priority order
     */
    public OcrEngineSelector(List<OcrEngine> engines) {
        this.engines = List.copyOf(engines);
    }

    /**
     * Finds an engine for the file.
     *
     * @param file receipt file
     * @return a supporting engine
     * @throws OcrException if no engine supports the file type
     */
    public OcrEngine select(Path file) throws OcrException {
        return engines.stream()
                .filter(e -> e.supports(file))
                .findFirst()
                .orElseThrow(() -> new OcrException("Unsupported file type: " + file.getFileName()
                        + ". Use an image (png, jpg, tif, bmp), a pdf, or a .txt file."));
    }
}
