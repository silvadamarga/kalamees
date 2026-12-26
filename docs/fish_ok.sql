-- Supabase project "kalamees": which records the server accepts. Mirrors land() in src/game.c (GK, the
-- far ice's biggest cm per kind, trophy fish up to +46%, weight +-5% plus rounding). Records made
-- before trophy fish still pass. Change it together with the game.
-- Dec 22: heavier perch (GK 125 -> 135) and pike (55 -> 63) for their length.
-- g0 is the older, lighter weight: records from before, and from pages not updated yet, still pass.
-- Dec 23: fish 11, the whitefish (siig).
-- Dec 26: fish 12 and 13, the ide (säinas) and the asp (tõugjas); fish 14 and 15, the eel (angerjas) and the wels (säga).
-- Safe to run again: it only replaces this one function and changes no records.
create or replace function public.fish_ok(p_fish integer, p_cm integer, p_g integer)
 returns boolean language sql immutable as $function$
  select coalesce((select p_cm between 1 and k.mx * 146 / 100 + 1
      and p_g between (p_cm ^ 3 * k.g0 / 10000 * 0.94)::int - 1 and ((p_cm + 1) ^ 3 * k.g1 / 10000 * 1.06)::int + 1
    from (values (1,125,135,38),(2,55,63,110),(3,95,95,61),(4,140,140,35),(5,60,60,85),(6,120,120,20),(7,156,156,60),
      (8,93,93,89),(9,105,105,49),(10,100,100,110),(11,90,90,55),
      (12,140,140,55),(13,100,100,85),(14,20,20,95),(15,70,70,150)) k(fish, g0, g1, mx)
    where k.fish = p_fish), false)
$function$;
