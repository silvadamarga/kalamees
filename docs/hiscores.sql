-- Supabase project "kalamees": the online lists. Run the whole file in the dashboard's SQL editor; safe to run again.
begin;

alter table public.winters add column if not exists dies integer;
alter table public.winters add column if not exists hardcore boolean not null default false;

-- submit_winter with the forecast; the one without p_dies stays for old pages
create or replace function public.submit_winter(p_player uuid, p_winter bigint, p_name text, p_mode integer,
  p_harsh boolean, p_minutes integer, p_alive boolean, p_dies integer)
returns void language plpgsql security definer set search_path to 'public'
as $function$
begin
  perform submit_winter(p_player, p_winter, p_name, p_mode, p_harsh, p_minutes, p_alive);
  update winters set dies = case when p_alive and p_dies >= p_minutes and p_dies <= p_minutes + 43200
      then minutes + p_dies - p_minutes end,     -- 43200: MAX_CATCHUP; 0 = the game does not know
      hardcore = hardcore and not alive
    where player = p_player and winter = p_winter;
end $function$;
revoke all on function public.submit_winter(uuid, bigint, text, integer, boolean, integer, boolean, integer) from public;
grant execute on function public.submit_winter(uuid, bigint, text, integer, boolean, integer, boolean, integer) to anon, authenticated;

-- Hardcore winters (Silver, Dec 30): harsh with one life. The page calls this one only for a winter that is hardcore, so everything else
-- works without it. A winter that isn't hardcore any more comes through the function above, which takes the mark away again. An ended
-- winter keeps the mark it ended with.
create or replace function public.submit_winter(p_player uuid, p_winter bigint, p_name text, p_mode integer,
  p_harsh boolean, p_minutes integer, p_alive boolean, p_dies integer, p_hardcore boolean)
returns void language plpgsql security definer set search_path to 'public'
as $function$
begin
  perform submit_winter(p_player, p_winter, p_name, p_mode, p_harsh, p_minutes, p_alive, p_dies);
  update winters set hardcore = coalesce(p_hardcore and p_harsh, false)
    where player = p_player and winter = p_winter and alive = p_alive;
end $function$;
revoke all on function public.submit_winter(uuid, bigint, text, integer, boolean, integer, boolean, integer, boolean) from public;
grant execute on function public.submit_winter(uuid, bigint, text, integer, boolean, integer, boolean, integer, boolean) to anon, authenticated;

-- Werewolf speedrun (Dec 25): minutes from a winter's start to its werewolf. Only submit_were writes here and only
-- hiscores() reads it (RLS on, no policies). The first time of a winter is kept; the game sends it again at every start
-- and when the player changes the name.
create table if not exists public.were_runs (
  player uuid not null,
  winter bigint not null,
  name text not null,
  mode smallint not null,
  minutes integer not null,
  at timestamptz not null default now(),
  primary key (player, winter)
);
alter table public.were_runs enable row level security;
revoke all on public.were_runs from public, anon, authenticated;

create or replace function public.submit_were(p_player uuid, p_winter bigint, p_name text, p_mode integer, p_minutes integer)
returns void language plpgsql security definer set search_path to 'public'
as $function$
begin
  if p_player is null or p_winter is null or p_name is null or p_name !~ '^[A-Z0-9 ]{1,5}$' or p_mode is null or p_mode not between 0 and 2
    or p_minutes is null or p_minutes < 1440 then return; end if;       -- under a day is not believable: the fastest of the first four took 4 days
  if (select count(*) from were_runs w where w.player = p_player) >= 200
    and not exists (select 1 from were_runs w where w.player = p_player and w.winter = p_winter) then return; end if;   -- rows a player can have
  insert into were_runs as w (player, winter, name, mode, minutes) values (p_player, p_winter, p_name, p_mode, p_minutes)
    on conflict (player, winter) do update set name = excluded.name where w.name <> excluded.name;
end $function$;
revoke all on function public.submit_were(uuid, bigint, text, integer, integer) from public;
grant execute on function public.submit_were(uuid, bigint, text, integer, integer) to anon, authenticated;

-- This week's biggest fish (Dec 26): each player's heaviest fish of any kind in a week. Weeks run from Monday 00:00 UTC and
-- are counted from 1970, as online.week() in web/shell.html does. Only submit_week writes here and only hiscores() reads it.
create table if not exists public.week_fish (
  player uuid not null,
  week integer not null,
  name text not null,
  fish smallint not null,
  cm smallint not null,
  g integer not null,
  at timestamptz not null default now(),
  primary key (player, week)
);
create index if not exists week_fish_week on public.week_fish (week, g desc);
alter table public.week_fish enable row level security;
revoke all on public.week_fish from public, anon, authenticated;

create or replace function public.this_week() returns integer language sql stable
as $function$ select floor((extract(epoch from now()) / 86400 + 3) / 7)::int $function$;

create or replace function public.submit_week(p_player uuid, p_week integer, p_name text, p_fish integer, p_cm integer, p_g integer)
returns void language plpgsql security definer set search_path to 'public'
as $function$
begin
  if p_player is null or p_name is null or p_name !~ '^[A-Z0-9 ]{1,5}$' or p_week is distinct from this_week()
    or fish_ok(p_fish, p_cm, p_g) is not true then return; end if;      -- fish_ok: docs/fish_ok.sql
  insert into week_fish as w (player, week, name, fish, cm, g) values (p_player, p_week, p_name, p_fish, p_cm, p_g)
    on conflict (player, week) do update set name = excluded.name, fish = excluded.fish, cm = excluded.cm, g = excluded.g, at = now()
    where excluded.g > w.g;
end $function$;
revoke all on function public.submit_week(uuid, integer, text, integer, integer, integer) from public;
grant execute on function public.submit_week(uuid, integer, text, integer, integer, integer) to anon, authenticated;

-- Respect (Dec 26): undersized fish a player ever let go. The game sends the whole number each time. It only grows, and after the
-- first number no faster than one fish in 10 seconds of real time. Only submit_respect writes here and only hiscores() reads it.
create table if not exists public.respect (
  player uuid primary key,
  name text not null,
  points integer not null,
  first_points integer not null,
  first_at timestamptz not null default now(),
  at timestamptz not null default now()
);
alter table public.respect enable row level security;
revoke all on public.respect from public, anon, authenticated;

create or replace function public.submit_respect(p_player uuid, p_name text, p_points integer)
returns void language plpgsql security definer set search_path to 'public'
as $function$
begin
  if p_player is null or p_name is null or p_name !~ '^[A-Z0-9 ]{1,5}$' or p_points is null or p_points not between 1 and 65535 then return; end if;
  insert into respect as r (player, name, points, first_points) values (p_player, p_name, p_points, p_points)
    on conflict (player) do update set name = excluded.name,
      points = greatest(r.points, least(excluded.points, r.first_points + 1 + floor(extract(epoch from now() - r.first_at) / 10)::int)),
      at = case when excluded.points > r.points then now() else r.at end
    where excluded.points > r.points or excluded.name <> r.name;
end $function$;
revoke all on function public.submit_respect(uuid, text, integer) from public;
grant execute on function public.submit_respect(uuid, text, integer) to anon, authenticated;

-- which address a time came from, as for the other tables (docs/player_ips.sql)
do $$ begin
  if to_regprocedure('public.log_player_ip()') is not null then
    create or replace trigger log_player_ip after insert or update on public.were_runs for each row execute function public.log_player_ip();
    create or replace trigger log_player_ip after insert or update on public.week_fish for each row execute function public.log_player_ip();
    create or replace trigger log_player_ip after insert or update on public.respect for each row execute function public.log_player_ip();
  end if;
end $$;

-- The radio's online lists in one call (Silver, Dec 22): list 0 longest winters that were not harsh
-- all the way (only old pages show it since Dec 26), 1 longest harsh (Silver, Dec 23: split, so that a player who died in a harsh winter gets a second
-- chance with a normal one; before, list 0 had every winter), 2 bear speedrun (the best 50 of each, each player once, plus the caller's own row), 3 the record fish (rank = fish), 4 werewolf speedrun (as 2),
-- 5 this week's biggest fish (the best 50 and the caller's own row), 6 respect (as 5, the points in minutes).
-- 7 longest hardcore winters (Dec 30), which are in list 1 too; mode is 3 for them.
-- began_h / seen_h: hours since the winter began / the player was last seen (bear, werewolf: killed, fish: caught, respect: earned).
-- winters.dies: the minutes a winter will last if its player stays away, worked out by the game when it is put
-- away (winter_dies() in src/game.c). It is only a forecast: until then the time grows with the clock, after it
-- the winter shows as ended, and nothing is stored, so a player who comes back alive (or kept playing offline)
-- is alive again with the time the game sends.
-- Lists 0 and 1 leave out a winter of at most 2 days (2880 minutes) whose player has no fish in fish_records (Dec 30): bots that
-- only opened the page filled them, and a winter nobody touches ends after 2307 minutes. Nothing is deleted: the player still
-- sees their own row, and everybody does after the first fish.
-- fish, cm, g: that player's biggest fish. Replaces top_winters, top_bears and best_fish, which stay for old pages.
create or replace function public.hiscores(p_player uuid default null)
returns table(list smallint, rank integer, name text, minutes integer, mode smallint, alive boolean, mine boolean,
  began_h integer, seen_h integer, fish smallint, cm smallint, g integer)
language sql stable security definer set search_path to 'public'
as $function$
  with x as (
    select v.*, coalesce(v.first_at - make_interval(mins => coalesce(v.first_min, 0)), v.at - make_interval(mins => v.minutes)) as began,
      -- a winter its player left behind for a newer one is over, also when its end was never sent
      v.alive and not exists (select 1 from winters n where n.player = v.player and n.winter <> v.winter
        and coalesce(n.first_at, n.at - make_interval(mins => n.minutes)) > coalesce(v.first_at, v.at - make_interval(mins => v.minutes))) as going,
      v.minutes + floor(extract(epoch from now() - v.at) / 60)::int as by_now   -- a game minute is a real one
    from winters v
  ), w as (
    select x.player, x.name, case when x.harsh and x.hardcore then 3 else x.mode end as mode, x.harsh, x.hardcore, x.at, x.began, x.going and (x.dies is null or x.by_now < x.dies) as alive,
      case when x.going and x.dies is not null then least(x.by_now, x.dies) else x.minutes end as minutes,
      exists (select 1 from fish_records f where f.player = x.player) as caught
    from x
  ), best as (
    select 0 as list, a.player, a.name, a.minutes, a.mode, a.at, a.began, a.alive, a.minutes as score
    from (select distinct on (w.player) * from w where not w.harsh and w.minutes > 0
      and (w.caught or w.minutes > 2880 or w.player = p_player) order by w.player, w.minutes desc, w.at) a
    union all
    select 1, a.player, a.name, a.minutes, a.mode, a.at, a.began, a.alive, a.minutes
    from (select distinct on (w.player) * from w where w.harsh and w.minutes > 0
      and (w.caught or w.minutes > 2880 or w.player = p_player) order by w.player, w.minutes desc, w.at) a
    union all
    select 7, a.player, a.name, a.minutes, a.mode, a.at, a.began, a.alive, a.minutes
    from (select distinct on (w.player) * from w where w.harsh and w.hardcore and w.minutes > 0
      and (w.caught or w.minutes > 2880 or w.player = p_player) order by w.player, w.minutes desc, w.at) a
    union all
    select 2, a.player, a.name, a.minutes, a.mode, a.at, null, false, -a.minutes
    from (select distinct on (b.player) * from bear_runs b order by b.player, b.minutes, b.at) a
    union all
    select 4, a.player, a.name, a.minutes, a.mode, a.at, null, false, -a.minutes
    from (select distinct on (b.player) * from were_runs b order by b.player, b.minutes, b.at) a
  ), ranked as (
    select b.*, (row_number() over (partition by b.list order by b.score desc, b.at))::int as rk from best b
  ), big as (
    select distinct on (f.player) f.player, f.fish, f.cm, f.g from fish_records f order by f.player, f.g desc, f.at
  ), rec as (
    select distinct on (f.fish) f.* from fish_records f order by f.fish, f.g desc, f.at
  ), wk as (
    select f.*, (row_number() over (order by f.g desc, f.at))::int as rk from week_fish f where f.week = this_week()
  ), resp as (
    select f.*, (row_number() over (order by f.points desc, f.at))::int as rk from respect f
  )
  select * from (
    select r.list::smallint, r.rk, r.name, r.minutes, r.mode, r.alive, coalesce(r.player = p_player, false),
      floor(extract(epoch from now() - r.began) / 3600)::int, floor(extract(epoch from now() - r.at) / 3600)::int, big.fish, big.cm, big.g
    from ranked r left join big on big.player = r.player where r.rk <= 50 or r.player = p_player
    union all
    select 3::smallint, rec.fish::int, rec.name, null, null, false, coalesce(rec.player = p_player, false),
      null, floor(extract(epoch from now() - rec.at) / 3600)::int, rec.fish, rec.cm, rec.g from rec
    union all
    select 5::smallint, wk.rk, coalesce((select n.name from winters n where n.player = wk.player order by n.at desc limit 1), wk.name),
      null, null, false, coalesce(wk.player = p_player, false),
      null, floor(extract(epoch from now() - wk.at) / 3600)::int, wk.fish, wk.cm, wk.g
    from wk where wk.rk <= 50 or wk.player = p_player
    union all
    select 6::smallint, resp.rk, resp.name, resp.points, null, false, coalesce(resp.player = p_player, false),
      null, floor(extract(epoch from now() - resp.at) / 3600)::int, big.fish, big.cm, big.g
    from resp left join big on big.player = resp.player where resp.rk <= 50 or resp.player = p_player
  ) q(list, rank, name, minutes, mode, alive, mine, began_h, seen_h, fish, cm, g)
  order by q.list, q.rank
$function$;
revoke all on function public.hiscores(uuid) from public;
grant execute on function public.hiscores(uuid) to anon, authenticated;

commit;
