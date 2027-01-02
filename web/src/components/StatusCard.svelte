<script lang="ts">
  import type { Device } from '$lib/api/device-api'
  import * as Card from '$lib/components/ui/card'

  let { device }: { device: Device } = $props()

  const ledColor = $derived(`#${device.ledColor.toString(16).padStart(6, '0')}`)
</script>

<Card.Root>
  <Card.Content class="flex flex-row items-center gap-4">
    <span class="size-7 shrink-0 rounded-full border shadow-inner" style:background-color={ledColor}></span>
    <div class="min-w-0 flex-1 font-mono text-sm">
      {#each device.lines as line, index (index)}
        <p class="h-5 truncate">{line}</p>
      {/each}
    </div>
    <span class="text-destructive text-sm">{device.error}</span>
  </Card.Content>
</Card.Root>
