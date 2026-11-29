package com.receiptscanner.export;

import com.fasterxml.jackson.dataformat.xml.XmlMapper;
import com.receiptscanner.model.Receipt;
import com.receiptscanner.model.ReceiptCollection;
import com.receiptscanner.util.Mappers;

import java.io.IOException;
import java.nio.file.Path;
import java.util.List;

/**
 * Exports expenses as XML ({@code <expenses><receipt>...</receipt></expenses>})
 * using Jackson's XML module.
 */
public class XmlExpenseExporter extends AbstractFileExporter {

    private final XmlMapper mapper = Mappers.xml();

    /** {@inheritDoc} */
    @Override
    public String getFormatName() {
        return "XML";
    }

    /** {@inheritDoc} */
    @Override
    public String getFileExtension() {
        return "xml";
    }

    /** {@inheritDoc} */
    @Override
    protected void write(List<Receipt> receipts, Path file) throws IOException {
        mapper.writeValue(file.toFile(), new ReceiptCollection(receipts));
    }

    /** {@inheritDoc} */
    @Override
    protected List<Receipt> read(Path file) throws IOException {
        return mapper.readValue(file.toFile(), ReceiptCollection.class).getReceipts();
    }
}
