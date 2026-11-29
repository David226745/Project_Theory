package com.receiptscanner.export;

import com.receiptscanner.exception.ExportException;

import java.nio.file.Path;
import java.util.List;
import java.util.Locale;

/**
 * Looks up an {@link ExpenseExporter} by format name or file extension.
 */
public class ExporterRegistry {

    private final List<ExpenseExporter> exporters;

    /**
     * Creates the registry.
     *
     * @param exporters available exporters
     */
    public ExporterRegistry(List<ExpenseExporter> exporters) {
        this.exporters = List.copyOf(exporters);
    }

    /**
     * Returns all exporters.
     *
     * @return exporters
     */
    public List<ExpenseExporter> all() {
        return exporters;
    }

    /**
     * Finds the exporter matching a file's extension.
     *
     * @param file a file such as {@code expenses.csv}
     * @return the exporter
     * @throws ExportException if the extension is unknown
     */
    public ExpenseExporter forFile(Path file) throws ExportException {
        String name = file.getFileName() == null ? "" : file.getFileName().toString().toLowerCase(Locale.ROOT);
        return exporters.stream()
                .filter(e -> name.endsWith("." + e.getFileExtension()))
                .findFirst()
                .orElseThrow(() -> new ExportException("Unknown file type: " + file.getFileName()
                        + " (use .json, .csv or .xml)"));
    }
}
