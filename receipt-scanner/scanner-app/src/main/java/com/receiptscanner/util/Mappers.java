package com.receiptscanner.util;

import com.fasterxml.jackson.databind.DeserializationFeature;
import com.fasterxml.jackson.databind.ObjectMapper;
import com.fasterxml.jackson.databind.SerializationFeature;
import com.fasterxml.jackson.datatype.jsr310.JavaTimeModule;
import com.fasterxml.jackson.dataformat.xml.XmlMapper;

/**
 * Factory for consistently configured Jackson mappers (ISO dates, pretty
 * printing, tolerant of unknown properties).
 */
public final class Mappers {

    private Mappers() {
    }

    /**
     * Creates a JSON mapper.
     *
     * @return configured {@link ObjectMapper}
     */
    public static ObjectMapper json() {
        return configure(new ObjectMapper());
    }

    /**
     * Creates an XML mapper.
     *
     * @return configured {@link XmlMapper}
     */
    public static XmlMapper xml() {
        return configure(new XmlMapper());
    }

    private static <T extends ObjectMapper> T configure(T mapper) {
        mapper.registerModule(new JavaTimeModule());
        mapper.disable(SerializationFeature.WRITE_DATES_AS_TIMESTAMPS);
        mapper.enable(SerializationFeature.INDENT_OUTPUT);
        mapper.disable(DeserializationFeature.FAIL_ON_UNKNOWN_PROPERTIES);
        return mapper;
    }
}
