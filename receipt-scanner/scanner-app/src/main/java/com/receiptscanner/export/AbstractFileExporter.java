package com.receiptscanner.export;

import com.receiptscanner.exception.ExportException;
import com.receiptscanner.model.Receipt;

import java.io.IOException;
import java.nio.file.Files;
import java.nio.file.Path;
import java.util.List;

/**
 * Template for file exporters: validates arguments, creates parent folders
 * and converts I/O errors into {@link ExportException}.
 */
public abstract class AbstractFileExporter implements ExpenseExporter {

    /** {@inheritDoc} */
    @Override
    public final void export(List<Receipt> receipts, Path file) throws ExportException {
        if (receipts == null) {
            throw new ExportException("Nothing to export");
        }
        if (file == null) {
            throw new ExportException("No output file given");
        }
        try {
            Path parent = file.toAbsolutePath().getParent();
            if (parent != null) {
                Files.createDirectories(parent);
            }
            write(receipts, file);
        } catch (IOException | RuntimeException e) {
            throw new ExportException("Could not write " + getFormatName() + " file " + file + ": " + e.getMessage(), e);
        }
    }

    /** {@inheritDoc} */
    @Override
    public final List<Receipt> load(Path file) throws ExportException {
        if (file == null || !Files.isRegularFile(file)) {
            throw new ExportException("File not found: " + file);
        }
        try {
            return read(file);
        } catch (IOException | RuntimeException e) {
            throw new ExportException("Could not read " + getFormatName() + " file " + file + ": " + e.getMessage(), e);
        }
    }

    /**
     * Writes the receipts; called after validation.
     *
     * @param receipts receipts to write
     * @param file     destination
     * @throws IOException on I/O failure
     */
    protected abstract void write(List<Receipt> receipts, Path file) throws IOException;

    /**
     * Reads the receipts; called after validation.
     *
     * @param file existing source file
     * @return the receipts
     * @throws IOException on I/O or format failure
     */
    protected abstract List<Receipt> read(Path file) throws IOException;
}
