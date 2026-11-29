package com.receiptscanner.export;

import com.fasterxml.jackson.core.type.TypeReference;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.receiptscanner.model.Receipt;
import com.receiptscanner.util.Mappers;

import java.io.IOException;
import java.nio.file.Path;
import java.util.List;

/**
 * Exports expenses as a JSON array using Jackson.
 */
public class JsonExpenseExporter extends AbstractFileExporter {

    private final ObjectMapper mapper = Mappers.json();

    /** {@inheritDoc} */
    @Override
    public String getFormatName() {
        return "JSON";
    }

    /** {@inheritDoc} */
    @Override
    public String getFileExtension() {
        return "json";
    }

    /** {@inheritDoc} */
    @Override
    protected void write(List<Receipt> receipts, Path file) throws IOException {
        mapper.writeValue(file.toFile(), receipts);
    }

    /** {@inheritDoc} */
    @Override
    protected List<Receipt> read(Path file) throws IOException {
        return mapper.readValue(file.toFile(), new TypeReference<List<Receipt>>() { });
    }
}
