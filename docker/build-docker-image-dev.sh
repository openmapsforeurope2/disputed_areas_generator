#!/bin/sh
DOCKER_NAME=disputed_areas_generator_dev
DOCKER_TAG="latest"

DOCKER_BUILDKIT=1 docker build --no-cache -t $DOCKER_NAME:$DOCKER_TAG -f Dockerfile.dev ./..