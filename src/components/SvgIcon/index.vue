<template>
  <svg class="svg-icon">
    <use :xlink:href="`#icon-${props.name}`"/>
  </svg>
</template>

<script setup>
const props = defineProps({
  name: {
    type: String,
    default: ''
  }
})
</script>
<style lang="scss" scoped>
.svg-icon {
  fill: currentColor;
}
</style>