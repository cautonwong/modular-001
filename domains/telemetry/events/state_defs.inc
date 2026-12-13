/* Private aggregate layouts shared by the event domain translation units.
 * Never include this file from a public header or a target: the public
 * headers expose only the opaque handle and storage box. */
struct nd_event_duration {
    uint8_t duration;
    uint8_t active;
};

struct nd_generic_event_state {
    struct nd_event_duration debounce;
    uint32_t accumulated_seconds;
};
