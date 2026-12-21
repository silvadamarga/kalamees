-- Supabase project "kalamees": which records the server accepts. Mirrors land() in src/game.c (GK, the
-- far ice's biggest cm per kind, trophy fish up to +46%, weight +-5% plus rounding). Records made
-- before trophy fish still pass. Change it together with the game.
create or replace function public.fish_ok(p_fish integer, p_cm integer, p_g integer)
 returns boolean language sql immutable as $function$
  select coalesce((select p_cm between 1 and k.mx * 146 / 100 + 1
      and p_g between (p_cm ^ 3 * k.gk / 10000 * 0.94)::int - 1 and ((p_cm + 1) ^ 3 * k.gk / 10000 * 1.06)::int + 1
    from (values (1,125,38),(2,55,110),(3,95,61),(4,140,35),(5,60,85),(6,120,20),(7,156,60),(8,93,89),(9,105,49),(10,100,110)) k(fish, gk, mx)
    where k.fish = p_fish), false)
$function$;
