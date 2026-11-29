package com.receiptscanner.model;

import com.fasterxml.jackson.dataformat.xml.annotation.JacksonXmlElementWrapper;
import com.fasterxml.jackson.dataformat.xml.annotation.JacksonXmlProperty;
import com.fasterxml.jackson.dataformat.xml.annotation.JacksonXmlRootElement;

import java.util.ArrayList;
import java.util.List;

/**
 * Root wrapper used for XML documents ({@code <expenses><receipt>...}), since
 * XML needs a single named root element.
 */
@JacksonXmlRootElement(localName = "expenses")
public class ReceiptCollection {

    @JacksonXmlElementWrapper(useWrapping = false)
    @JacksonXmlProperty(localName = "receipt")
    private List<Receipt> receipts = new ArrayList<>();

    /** No-arg constructor required by Jackson. */
    public ReceiptCollection() {
    }

    /**
     * Wraps a list of receipts.
     *
     * @param receipts receipts to wrap
     */
    public ReceiptCollection(List<Receipt> receipts) {
        this.receipts = new ArrayList<>(receipts);
    }

    /** @return the wrapped receipts */
    public List<Receipt> getReceipts() {
        return receipts;
    }

    /** @param receipts the receipts to wrap */
    public void setReceipts(List<Receipt> receipts) {
        this.receipts = receipts == null ? new ArrayList<>() : receipts;
    }
}
