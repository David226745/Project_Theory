package com.receiptscanner.export;

import com.receiptscanner.exception.ExportException;
import com.receiptscanner.model.Receipt;

import java.nio.file.Path;
import java.util.List;

/**
 * Saves expenses to a file format and loads them back.
 */
public interface ExpenseExporter {

    /**
     * Returns the format name.
     *
     * @return e.g. "JSON"
     */
    String getFormatName();

    /**
     * Returns the default file extension without the dot.
     *
     * @return e.g. "json"
     */
    String getFileExtension();

    /**
     * Writes the receipts to a file, replacing it if it exists.
     *
     * @param receipts receipts to write
     * @param file     destination
     * @throws ExportException if the file cannot be written
     */
    void export(List<Receipt> receipts, Path file) throws ExportException;

    /**
     * Reads receipts from a file written by {@link #export}.
     *
     * @param file source file
     * @return the receipts
     * @throws ExportException if the file is missing or malformed
     */
    List<Receipt> load(Path file) throws ExportException;
}
