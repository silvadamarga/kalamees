-- The radio's online lists in one call (Silver, Dec 22): list 0 longest winters, 1 longest harsh, 2 bear
-- speedrun (the best 50 of each, each player once, plus the caller's own row), 3 the record fish (rank = fish).
-- began_h / seen_h: hours since the winter began / the player was last seen (bear: killed, fish: caught).
-- fish, cm, g: that player's biggest fish. Replaces top_winters, top_bears and best_fish, which stay for old pages.
create or replace function public.hiscores(p_player uuid default null)
returns table(list smallint, rank integer, name text, minutes integer, mode smallint, alive boolean, mine boolean,
  began_h integer, seen_h integer, fish smallint, cm smallint, g integer)
language sql stable security definer set search_path to 'public'
as $function$
  with w as (
    select x.*, coalesce(x.first_at - make_interval(mins => coalesce(x.first_min, 0)), x.at - make_interval(mins => x.minutes)) as began
    from winters x where x.minutes > 0
  ), best as (
    select 0 as list, a.player, a.name, a.minutes, a.mode, a.at, a.began,
      -- a winter its player left behind for a newer one is over, also when its end was never sent
      a.alive and not exists (select 1 from winters n where n.player = a.player and n.winter <> a.winter
        and coalesce(n.first_at, n.at - make_interval(mins => n.minutes)) > coalesce(a.first_at, a.at - make_interval(mins => a.minutes))) as alive,
      a.minutes as score
    from (select distinct on (w.player) * from w order by w.player, w.minutes desc, w.at) a
    union all
    select 1, a.player, a.name, a.minutes, a.mode, a.at, a.began,
      a.alive and not exists (select 1 from winters n where n.player = a.player and n.winter <> a.winter
        and coalesce(n.first_at, n.at - make_interval(mins => n.minutes)) > coalesce(a.first_at, a.at - make_interval(mins => a.minutes))),
      a.minutes
    from (select distinct on (w.player) * from w where w.harsh order by w.player, w.minutes desc, w.at) a
    union all
    select 2, a.player, a.name, a.minutes, a.mode, a.at, null, false, -a.minutes
    from (select distinct on (b.player) * from bear_runs b order by b.player, b.minutes, b.at) a
  ), ranked as (
    select b.*, (row_number() over (partition by b.list order by b.score desc, b.at))::int as rk from best b
  ), big as (
    select distinct on (f.player) f.player, f.fish, f.cm, f.g from fish_records f order by f.player, f.g desc, f.at
  ), rec as (
    select distinct on (f.fish) f.* from fish_records f order by f.fish, f.g desc, f.at
  )
  select * from (
    select r.list::smallint, r.rk, r.name, r.minutes, r.mode, r.alive, coalesce(r.player = p_player, false),
      floor(extract(epoch from now() - r.began) / 3600)::int, floor(extract(epoch from now() - r.at) / 3600)::int, big.fish, big.cm, big.g
    from ranked r left join big on big.player = r.player where r.rk <= 50 or r.player = p_player
    union all
    select 3::smallint, rec.fish::int, rec.name, null, null, false, coalesce(rec.player = p_player, false),
      null, floor(extract(epoch from now() - rec.at) / 3600)::int, rec.fish, rec.cm, rec.g from rec
  ) q(list, rank, name, minutes, mode, alive, mine, began_h, seen_h, fish, cm, g)
  order by q.list, q.rank
$function$;
revoke all on function public.hiscores(uuid) from public;
grant execute on function public.hiscores(uuid) to anon, authenticated;
