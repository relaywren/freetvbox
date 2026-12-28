#!/bin/sh
set -eu
cd "$(dirname "$0")/../.."

out=build/health/soak
presses=${FREETVBOX_SOAK_PRESSES:-24000}
seeds=${FREETVBOX_SOAK_SEEDS:-1 2}
outside_growth_limit_kb=${FREETVBOX_SOAK_OUTSIDE_MALLOC_GROWTH_KB:-1024}
heap_growth_limit_kb=${FREETVBOX_SOAK_HEAP_GROWTH_KB:-128}
objects_growth_limit=${FREETVBOX_SOAK_OBJECTS_GROWTH:-40}
lv_mem_growth_limit=${FREETVBOX_SOAK_LV_MEM_GROWTH:-32768}
least_checkpoints=20

main() {
  local seed failed=0
  rm -rf $out
  mkdir -p $out
  trap 'rm -f $out/preview' EXIT
  FREETVBOX_HOST_BUILD_ONLY=1 HOST_OUT=$out ./ui/host/build-host.sh
  for seed in $seeds; do
    soak "$seed" || failed=1
  done
  [ $failed = 0 ] || { echo "HOST SOAK FAILED"; exit 1; }
  echo "HOST SOAK PASSED"
}

soak() {
  local seed=$1 log=$out/seed-$1.log
  FREETVBOX_SOAK_PRESSES=$presses FREETVBOX_SOAK_SEED=$seed $out/preview $out > "$log" 2>&1 || {
    tail -n 20 "$log"
    echo "Seed $seed: the preview failed or crashed; see $log"
    return 1
  }
  grep -q '^SOAK RESULT ' "$log" || { echo "Seed $seed: no SOAK RESULT line in $log"; return 1; }
  awk -v outside_limit=$outside_growth_limit_kb -v objects_limit=$objects_growth_limit \
    -v lv_limit=$lv_mem_growth_limit -v heap_limit=$heap_growth_limit_kb \
    -v least=$least_checkpoints '
    function field(name,    rest) { rest = $0; sub(".*" name "=", "", rest); sub(/ .*/, "", rest); return rest + 0 }
    function trend(values, from, to,    i, count, mean_x, mean_y, across, spread) {
      count = to - from + 1
      for (i = from; i <= to; i++) { mean_x += presses[i]; mean_y += values[i] }
      mean_x /= count
      mean_y /= count
      for (i = from; i <= to; i++) {
        across += (presses[i] - mean_x) * (values[i] - mean_y)
        spread += (presses[i] - mean_x) ^ 2
      }
      return across / spread * (presses[to] - presses[from])
    }
    /^SOAK PRESSES=/ { presses[++points] = field("PRESSES"); objects[points] = field("OBJECTS"); lv[points] = field("LV_MEM_USED"); heap[points] = field("HEAP_KB"); outside[points] = field("OUTSIDE_MALLOC_KB") }
    /^SOAK RESULT / { result = $0 }
    END {
      $0 = result
      warm_up = field("WARM_UP")
      for (first = 1; first <= points && presses[first] <= warm_up; first++);
      if (points - first + 1 < least) { print "  FAIL too few checkpoints after warm-up"; exit 1 }
      objects_growth = trend(objects, first, points)
      lv_growth = trend(lv, first, points)
      heap_growth = trend(heap, first, points)
      outside_growth = trend(outside, first, points)
      printf "Seed %d, %d presses after %d warm-up: RSS %d KB at start, %d KB after warm-up, %d KB at end; ",
        field("SEED"), field("PRESSES") - warm_up, warm_up, field("RSS_KB_START"), field("RSS_KB_WARM"),
        field("RSS_KB_END")
      printf "objects trend %+d over %d checkpoints; LVGL memory trend %+d bytes; ", objects_growth,
        points - first + 1, lv_growth
      printf "live heap trend %+d KB; memory outside malloc %d KB after warm-up, trend %+d KB\n", heap_growth,
        outside[first], outside_growth
      failed = 0
      if (outside[points] <= 0) { print "  FAIL no memory outside malloc in the last checkpoint"; failed = 1 }
      if (outside_growth > outside_limit) {
        printf "  FAIL memory outside malloc grew %d KB (limit %d)\n", outside_growth, outside_limit
        failed = 1
      }
      if (objects_growth > objects_limit) {
        printf "  FAIL LVGL objects grew by %d (limit %d)\n", objects_growth, objects_limit
        failed = 1
      }
      if (heap_growth > heap_limit) {
        printf "  FAIL live heap grew %d KB (limit %d)\n", heap_growth, heap_limit
        failed = 1
      }
      if (lv_growth > lv_limit) {
        printf "  FAIL LVGL memory grew %d bytes (limit %d)\n", lv_growth, lv_limit
        failed = 1
      }
      exit failed
    }' "$log"
}

main "$@"
