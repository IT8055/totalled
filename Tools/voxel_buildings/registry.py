"""Building names grouped by theme (module in models/)."""
THEMES = {
    "downtown": ["shop_terrace_a", "shop_terrace_b", "shop_terrace_c", "shop_terrace_d", "bank_corner",
                 "pub_corner", "office_block", "cinema", "department_store"],
    "motorway": ["overpass_span", "gantry_sign", "petrol_station", "billboard_big"],
    "seaside": ["beach_hut", "arcade", "chip_shop_seaside", "seafront_hotel", "ice_cream_kiosk",
                "clock_tower", "pier_entrance", "helter_skelter", "souvenir_shop", "lighthouse"],
    "docklands": ["dock_stack_a", "dock_stack_b", "dock_stack_c", "dock_warehouse_a", "dock_warehouse_b",
                  "dock_signal_box", "dock_fuel_tank", "dock_crane", "dock_port_office"],
    "village": ["village_cottage_a", "village_cottage_b", "village_cottage_c", "village_pub", "village_church",
                "village_shop", "village_cross", "village_barn", "village_hedge", "village_wall",
                "village_bridge_parapet"],
}
ALL = [n for v in THEMES.values() for n in v]
