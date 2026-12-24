require 'json'

package = JSON.parse(File.read(File.join(__dir__, 'package.json')))

Pod::Spec.new do |s|
  s.name = 'ButirScanner'
  s.version = package['version']
  s.summary = 'Answer sheet scanner for Butir.'
  s.homepage = 'https://github.com/mafiefa02/butir'
  s.license = { :type => 'UNLICENSED' }
  s.author = 'Butir'
  s.platforms = { :ios => min_ios_version_supported }
  s.source = { :path => '.' }
  s.source_files = 'cpp/**/*.{cpp,hpp}', 'core/{include,src}/**/*.{cpp,hpp}'
  s.public_header_files = []
  s.pod_target_xcconfig = {
    'HEADER_SEARCH_PATHS' => '$(inherited) "${PODS_TARGET_SRCROOT}/core/include" "${PODS_TARGET_SRCROOT}/vendor"',
  }

  load 'nitrogen/generated/ios/ButirScanner+autolinking.rb'
  add_nitrogen_files(s)

  s.dependency 'React-jsi'
  s.dependency 'React-callinvoker'
  install_modules_dependencies(s)
end
