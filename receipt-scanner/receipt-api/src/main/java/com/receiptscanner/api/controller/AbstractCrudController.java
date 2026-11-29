package com.receiptscanner.api.controller;

import com.receiptscanner.api.exception.ResourceNotFoundException;
import com.receiptscanner.api.model.Identifiable;
import jakarta.validation.Valid;
import org.springframework.data.mongodb.repository.MongoRepository;
import org.springframework.format.annotation.DateTimeFormat;
import org.springframework.http.ResponseEntity;
import org.springframework.web.bind.annotation.DeleteMapping;
import org.springframework.web.bind.annotation.GetMapping;
import org.springframework.web.bind.annotation.PathVariable;
import org.springframework.web.bind.annotation.PostMapping;
import org.springframework.web.bind.annotation.PutMapping;
import org.springframework.web.bind.annotation.RequestBody;
import org.springframework.web.bind.annotation.RequestParam;
import org.springframework.web.servlet.support.ServletUriComponentsBuilder;

import java.net.URI;
import java.time.LocalDate;
import java.util.List;
import java.util.Map;

/**
 * Generic REST CRUD controller. Subclasses supply the repository, the
 * resource name and the "delete older than" query; they may also customize
 * filtering and creation through the protected hooks.
 *
 * <ul>
 *   <li>POST   /resource</li>
 *   <li>GET    /resource</li>
 *   <li>GET    /resource/{id}</li>
 *   <li>PUT    /resource/{id}</li>
 *   <li>DELETE /resource/{id}</li>
 *   <li>DELETE /resource?before=yyyy-MM-dd</li>
 * </ul>
 *
 * @param <T> document type
 */
public abstract class AbstractCrudController<T extends Identifiable> {

    private final MongoRepository<T, String> repository;
    private final String resourceName;

    /**
     * Creates the controller.
     *
     * @param repository   repository of the resource
     * @param resourceName singular name used in error messages
     */
    protected AbstractCrudController(MongoRepository<T, String> repository, String resourceName) {
        this.repository = repository;
        this.resourceName = resourceName;
    }

    /**
     * Creates a resource.
     *
     * @param body validated resource (any id in it is ignored)
     * @return 201 with the saved resource and its location
     */
    @PostMapping
    public ResponseEntity<T> create(@Valid @RequestBody T body) {
        body.setId(null);
        T saved = repository.save(prepareForCreate(body));
        URI location = ServletUriComponentsBuilder.fromCurrentRequest().path("/{id}").buildAndExpand(saved.getId()).toUri();
        return ResponseEntity.created(location).body(saved);
    }

    /**
     * Lists resources, optionally filtered by query parameters.
     *
     * @param filters query parameters
     * @return matching resources
     */
    @GetMapping
    public List<T> list(@RequestParam Map<String, String> filters) {
        return findAll(filters);
    }

    /**
     * Returns one resource.
     *
     * @param id resource id
     * @return the resource
     * @throws ResourceNotFoundException if it does not exist (404)
     */
    @GetMapping("/{id}")
    public T get(@PathVariable String id) {
        return repository.findById(id).orElseThrow(() -> new ResourceNotFoundException(resourceName, id));
    }

    /**
     * Replaces a resource.
     *
     * @param id   resource id
     * @param body new content
     * @return the saved resource
     * @throws ResourceNotFoundException if it does not exist (404)
     */
    @PutMapping("/{id}")
    public T update(@PathVariable String id, @Valid @RequestBody T body) {
        if (!repository.existsById(id)) {
            throw new ResourceNotFoundException(resourceName, id);
        }
        body.setId(id);
        return repository.save(body);
    }

    /**
     * Deletes one resource.
     *
     * @param id resource id
     * @return 204 No Content
     * @throws ResourceNotFoundException if it does not exist (404)
     */
    @DeleteMapping("/{id}")
    public ResponseEntity<Void> delete(@PathVariable String id) {
        if (!repository.existsById(id)) {
            throw new ResourceNotFoundException(resourceName, id);
        }
        repository.deleteById(id);
        return ResponseEntity.noContent().build();
    }

    /**
     * Deletes every resource dated before the given day.
     *
     * @param before exclusive upper bound (yyyy-MM-dd)
     * @return {@code {"deleted": n}}
     */
    @DeleteMapping(params = "before")
    public Map<String, Long> deleteBefore(@RequestParam @DateTimeFormat(iso = DateTimeFormat.ISO.DATE) LocalDate before) {
        return Map.of("deleted", deleteOlderThan(before));
    }

    /**
     * Deletes resources dated before a day.
     *
     * @param date exclusive upper bound
     * @return number deleted
     */
    protected abstract long deleteOlderThan(LocalDate date);

    /**
     * Returns resources matching the filters; by default ignores them.
     *
     * @param filters query parameters
     * @return resources
     */
    protected List<T> findAll(Map<String, String> filters) {
        return repository.findAll();
    }

    /**
     * Hook called before a new resource is saved.
     *
     * @param body the validated resource
     * @return the resource to save
     */
    protected T prepareForCreate(T body) {
        return body;
    }
}
