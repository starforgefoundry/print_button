<script lang="ts">
  import type { Device } from '$lib/api/device-api'
  import { Button } from '$lib/components/ui/button'
  import * as Card from '$lib/components/ui/card'
  import { Input } from '$lib/components/ui/input'
  import { Label } from '$lib/components/ui/label'
  import { Action, type DeviceManager } from '$lib/device/device-manager.svelte'

  let { manager, device }: { manager: DeviceManager; device: Device } = $props()
</script>

<Card.Root>
  <Card.Header>
    <Card.Title>Server</Card.Title>
  </Card.Header>
  <Card.Content class="flex flex-col gap-4">
    <div class="flex flex-col gap-2">
      <Label for="server-url">Address</Label>
      <Input id="server-url" type="url" placeholder="https://farm.example.com" bind:value={manager.serverUrl} />
    </div>
    <div class="flex flex-col gap-2">
      <Label for="token">Token</Label>
      <Input
        id="token"
        type="password"
        autocomplete="off"
        placeholder={device.hasToken ? 'Saved' : ''}
        bind:value={manager.token}
      />
    </div>
  </Card.Content>
  <Card.Footer>
    <Button
      class="w-full"
      onclick={() => manager.saveServer()}
      disabled={!manager.canSaveServer || manager.isPending(Action.SAVE_SERVER)}
    >
      Save
    </Button>
  </Card.Footer>
</Card.Root>
