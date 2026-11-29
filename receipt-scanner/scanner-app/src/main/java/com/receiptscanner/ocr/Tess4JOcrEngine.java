package com.receiptscanner.ocr;

import com.receiptscanner.exception.OcrException;
import net.sourceforge.tess4j.ITesseract;
import net.sourceforge.tess4j.Tesseract;
import net.sourceforge.tess4j.TesseractException;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.Set;

/**
 * OCR engine backed by Tesseract through Tess4J. Needs a {@code tessdata}
 * folder containing the trained data for the configured language(s).
 */
public class Tess4JOcrEngine extends AbstractFileOcrEngine {

    private final String tessdataPath;
    private final String language;

    /**
     * Creates the engine.
     *
     * @param tessdataPath folder holding {@code *.traineddata} files
     * @param language     Tesseract language string, e.g. {@code "eng"} or {@code "eng+fra"}
     */
    public Tess4JOcrEngine(String tessdataPath, String language) {
        super(Set.of("png", "jpg", "jpeg", "tif", "tiff", "bmp", "gif", "pdf"));
        this.tessdataPath = tessdataPath;
        this.language = language;
    }

    /** {@inheritDoc} */
    @Override
    public String getName() {
        return "Tesseract (Tess4J)";
    }

    /** {@inheritDoc} */
    @Override
    protected String doExtract(Path file) throws OcrException {
        if (tessdataPath == null || !Files.isDirectory(Path.of(tessdataPath))) {
            throw new OcrException("tessdata folder not found: '" + tessdataPath
                    + "'. Set ocr.tessdata in config.properties or the TESSDATA_PREFIX variable.");
        }
        ITesseract tesseract = new Tesseract();
        tesseract.setDatapath(tessdataPath);
        tesseract.setLanguage(language);
        tesseract.setPageSegMode(6); // assume a single uniform block of text
        try {
            return tesseract.doOCR(file.toFile());
        } catch (TesseractException e) {
            throw new OcrException("Tesseract failed on " + file.getFileName() + ": " + e.getMessage(), e);
        } catch (UnsatisfiedLinkError | NoClassDefFoundError e) {
            throw new OcrException("Tesseract native library could not be loaded: " + e.getMessage(), e);
        }
    }
}
